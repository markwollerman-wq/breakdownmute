// Breakdown Mute (WOLLER) - plugin processor.
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const char* laneWord (int lane)
{
    static const char* w[bdm::kNumLanes] = { "Kick", "Bass", "Hats", "Snare", "Music", "WashPad", "SubDrone" };
    return w[std::clamp (lane, 0, bdm::kNumLanes - 1)];
}

juce::String safeName (juce::String s)
{
    s = s.replace ("#", "s");
    juce::String out;
    for (auto c : s)
        out << (juce::CharacterFunctions::isLetterOrDigit (c) || c == ' ' || c == '-' || c == '_' || c == '.' ? juce::String::charToString (c) : juce::String ("_"));
    return out.trim().substring (0, 60);
}

juce::File uniqueFile (const juce::File& dir, const juce::String& base, const juce::String& ext)
{
    auto f = dir.getChildFile (base + ext);
    for (int n = 2; f.exists(); ++n) f = dir.getChildFile (base + "_" + juce::String (n) + ext);
    return f;
}
} // namespace

BrkProcessor::BrkProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    applySettings (bdm::Settings::defaults());
    renderThread = std::thread ([this] { renderLoop(); });
    startTimerHz (20);
}

BrkProcessor::~BrkProcessor()
{
    stopTimer();
    quit = true;
    wake.signal();
    if (renderThread.joinable()) renderThread.join();
}

bool BrkProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return l.getMainInputChannelSet() == out;
}

// ================================================================ settings
juce::Identifier BrkProcessor::idFor (const std::string& key)
{
    return juce::Identifier (juce::String (key).replaceCharacter ('.', '_'));
}

double BrkProcessor::getSetting (const std::string& key) const
{
    auto* p = bdm::findParam (key);
    return (double) settings.getProperty (idFor (key), p != nullptr ? p->def : 0.0);
}

void BrkProcessor::setSetting (const std::string& key, double v)
{
    if (auto* p = bdm::findParam (key)) v = std::clamp (v, p->minV, p->maxV);
    if (std::abs (getSetting (key) - v) < 1e-9 && settings.hasProperty (idFor (key))) return;
    settings.setProperty (idFor (key), v, nullptr);
    requestRender();
    sendChangeMessage();
}

bdm::Settings BrkProcessor::currentSettings() const
{
    bdm::Settings s = bdm::Settings::defaults();
    for (auto& p : bdm::allParams()) s.set (p.key, getSetting (p.key));
    return s;
}

void BrkProcessor::applySettings (const bdm::Settings& s)
{
    for (auto& p : bdm::allParams()) settings.setProperty (idFor (p.key), s.get (p.key), nullptr);
    requestRender();
    sendChangeMessage();
}

void BrkProcessor::resetAll()
{
    currentRecipe = "Standard";
    applySettings (bdm::Settings::defaults());
}

// ================================================================ clips
bool BrkProcessor::loadFile (int lane, const juce::File& file, juce::String& error)
{
    if (lane < 0 || lane >= bdm::kNumSources) { error = "This lane is made from the other clips"; return false; }
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) { error = "Can't read " + file.getFileName() + " (use WAV, AIFF, FLAC, MP3 or OGG)"; return false; }
    if (reader->lengthInSamples < 16) { error = file.getFileName() + " is empty"; return false; }
    if (reader->lengthInSamples > (juce::int64) (reader->sampleRate * 180.0)) { error = file.getFileName() + " is longer than 3 minutes - drop the loop, not the whole track"; return false; }
    Clip c;
    c.origSr = reader->sampleRate;
    c.orig.setSize ((int) juce::jmin (2u, reader->numChannels), (int) reader->lengthInSamples);
    reader->read (&c.orig, 0, (int) reader->lengthInSamples, 0, true, c.orig.getNumChannels() > 1);
    c.name = file.getFileNameWithoutExtension();
    c.path = file.getFullPathName();
    {
        const juce::ScopedLock sl (clipLock);
        clips[(size_t) lane] = std::move (c);
    }
    resampleClip (lane);
    requestRender();
    sendChangeMessage();
    return true;
}

void BrkProcessor::resampleClip (int lane)
{
    const juce::ScopedLock sl (clipLock);
    auto& c = clips[(size_t) lane];
    if (c.orig.getNumSamples() == 0) { c.audio.reset(); return; }
    auto a = std::make_shared<bdm::Audio>();
    const double ratio = c.origSr / renderSr;
    const int n = (int) std::floor (c.orig.getNumSamples() / ratio);
    a->resize (n);
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* in = c.orig.getReadPointer (juce::jmin (ch, c.orig.getNumChannels() - 1));
        if (std::abs (ratio - 1.0) < 1e-9)
            std::copy (in, in + n, a->ch[ch].begin());
        else
        {
            // pad the end so the interpolator never reads past the clip
            std::vector<float> padded ((size_t) c.orig.getNumSamples() + 16, 0.0f);
            std::copy (in, in + c.orig.getNumSamples(), padded.begin());
            juce::LagrangeInterpolator li;
            li.process (ratio, padded.data(), a->ch[ch].data(), n);
        }
    }
    c.audio = std::move (a);
}

void BrkProcessor::clearLane (int lane)
{
    if (lane < 0 || lane >= bdm::kNumSources) return;
    {
        const juce::ScopedLock sl (clipLock);
        clips[(size_t) lane] = Clip();
    }
    requestRender();
    sendChangeMessage();
}

bool BrkProcessor::hasClip (int lane) const
{
    const juce::ScopedLock sl (clipLock);
    return lane >= 0 && lane < bdm::kNumSources && clips[(size_t) lane].audio != nullptr;
}

juce::String BrkProcessor::getClipName (int lane) const
{
    const juce::ScopedLock sl (clipLock);
    return lane >= 0 && lane < bdm::kNumSources ? clips[(size_t) lane].name : juce::String();
}

std::shared_ptr<const bdm::Audio> BrkProcessor::getClip (int lane) const
{
    const juce::ScopedLock sl (clipLock);
    return lane >= 0 && lane < bdm::kNumSources ? clips[(size_t) lane].audio : nullptr;
}

// ================================================================ rendering
void BrkProcessor::generate()
{
    generated = true;
    requestRender();
    sendChangeMessage();
}

void BrkProcessor::requestRender()
{
    if (! generated) return;
    auto job = std::make_unique<Job>();
    job->s = currentSettings();
    job->sr = renderSr;
    job->bpm = hostBpm.load();
    {
        const juce::ScopedLock sl (clipLock);
        for (int k = 0; k < bdm::kNumSources; ++k) job->src[(size_t) k] = clips[(size_t) k].audio;
    }
    {
        const juce::ScopedLock sl (jobLock);
        pendingJob = std::move (job);   // only the newest job matters
    }
    renderPending = true;
    wake.signal();
}

void BrkProcessor::renderLoop()
{
    while (! quit.load())
    {
        wake.wait (500);
        while (! quit.load())
        {
            std::unique_ptr<Job> job;
            {
                const juce::ScopedLock sl (jobLock);
                job = std::move (pendingJob);
            }
            if (job == nullptr) break;
            renderBusy = true;
            renderPending = false;
            bdm::RenderInput in;
            in.sr = job->sr;
            in.bpm = job->bpm;
            in.s = job->s;
            for (int k = 0; k < bdm::kNumSources; ++k) in.src[(size_t) k] = job->src[(size_t) k].get();
            auto r = std::make_shared<const bdm::RenderResult> (bdm::render (in));
            publish (r);
            renderBusy = false;
            sendChangeMessage();   // async: the editor refreshes on the message thread
        }
    }
}

void BrkProcessor::publish (std::shared_ptr<const bdm::RenderResult> r)
{
    {
        const juce::SpinLock::ScopedLockType sl (resultLock);
        result = r;
    }
    const juce::SpinLock::ScopedLockType sl (playLock);
    if (previewing.load() && playing != nullptr)
    {
        playingOld = playing;   // crossfade from what's playing now
        xfadeLen = juce::jmax (1, (int) (renderSr * 0.012));
        xfadeLeft = xfadeLen;
    }
    playing = r;
    if (playPos.load() >= r->total)
    {
        if (looping.load()) playPos = 0;
        else previewing = false;
    }
}

std::shared_ptr<const bdm::RenderResult> BrkProcessor::getResult() const
{
    const juce::SpinLock::ScopedLockType sl (resultLock);
    return result;
}

bool BrkProcessor::hasResult() const
{
    auto r = getResult();
    return r != nullptr && r->ok;
}

void BrkProcessor::timerCallback()
{
    if (bpmChanged.exchange (false)) { requestRender(); sendChangeMessage(); }
}

// ================================================================ audio
void BrkProcessor::prepareToPlay (double sampleRate, int)
{
    if (sampleRate > 0.0 && std::abs (sampleRate - renderSr) > 0.5)
    {
        renderSr = sampleRate;
        for (int k = 0; k < bdm::kNumSources; ++k) resampleClip (k);
        previewing = false;
        requestRender();
    }
}

void BrkProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm >= 40.0 && *bpm <= 300.0)
                {
                    bpmFromHost = true;
                    if (std::abs (*bpm - hostBpm.load()) > 0.005) { hostBpm = *bpm; bpmChanged = true; }
                }

    // the track's own audio passes through untouched; the preview is added on top
    if (! previewing.load()) return;
    std::shared_ptr<const bdm::RenderResult> r, old;
    {
        const juce::SpinLock::ScopedTryLockType sl (playLock);
        if (! sl.isLocked()) return;
        r = playing;
        old = playingOld;
    }
    if (r == nullptr || ! r->ok || r->total == 0) return;
    const int so = solo.load();
    auto src = [so] (const bdm::RenderResult& rr) -> const bdm::Audio*
    {
        if (so >= 0 && so < bdm::kNumLanes) return rr.active[(size_t) so] ? &rr.lanes[(size_t) so] : nullptr;
        return &rr.mix;
    };
    const bdm::Audio* a = src (*r);
    const bdm::Audio* b = old != nullptr ? src (*old) : nullptr;
    const int n = buffer.getNumSamples(), len = r->total, chans = buffer.getNumChannels();
    const bool loop = looping.load();
    int p = playPos.load(), xf = xfadeLeft.load();
    for (int i = 0; i < n; ++i)
    {
        if (p >= len)
        {
            if (! loop) { previewing = false; break; }
            p = 0;
        }
        const float f = (xf > 0 && b != nullptr) ? (float) xf / (float) juce::jmax (1, xfadeLen) : 0.0f;
        for (int c = 0; c < chans; ++c)
        {
            const int ch = juce::jmin (c, 1);
            float v = a != nullptr ? a->ch[ch][(size_t) p] : 0.0f;
            if (f > 0.0f) v = v * (1.0f - f) + (p < b->size() ? b->ch[ch][(size_t) p] : 0.0f) * f;
            buffer.addSample (c, i, v);
        }
        if (xf > 0) --xf;
        ++p;
    }
    playPos = p;
    xfadeLeft = xf;
}

void BrkProcessor::setPreviewing (bool on)
{
    if (on && ! hasResult()) return;
    {
        const juce::SpinLock::ScopedLockType sl (playLock);
        playing = getResult();
        playingOld.reset();
    }
    xfadeLeft = 0;
    playPos = 0;
    previewing = on;
    sendChangeMessage();
}

void BrkProcessor::setSolo (int lane)
{
    solo = (lane >= 0 && lane < bdm::kNumLanes && solo.load() != lane) ? lane : -1;
    sendChangeMessage();
}

// ================================================================ files
juce::File BrkProcessor::woller()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("WOLLER").getChildFile ("Breakdown Mute");
}

juce::String BrkProcessor::laneFileName (int lane) const
{
    auto r = getResult();
    juce::String src;
    if (lane < bdm::kNumSources) src = getClipName (lane);
    else if (lane == bdm::Pad) src = getClipName (bdm::Music);
    else src = getClipName (bdm::Bass);
    if (src.isEmpty()) src = "Breakdown";
    juce::String name = src + "_BD-" + laneWord (lane);
    if (lane == bdm::Sub && r != nullptr && r->subNote.length() > 0) name << "-" << juce::String (r->subNote);
    if (r != nullptr) name << "_" << r->bars << "bars_" << juce::String (r->bpm, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") << "bpm";
    return safeName (name);
}

bool BrkProcessor::writeWav (const juce::File& f, const bdm::Audio& a, double sr)
{
    f.getParentDirectory().createDirectory();
    f.deleteFile();
    std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
    if (os == nullptr) return false;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    if (w == nullptr) return false;
    os.release();   // the writer owns the stream now
    const float* chans[2] = { a.ch[0].data(), a.ch[1].data() };
    return w->writeFromFloatArrays (chans, 2, a.size());
}

juce::File BrkProcessor::writeLaneForDrag (int lane)
{
    auto r = getResult();
    if (r == nullptr || ! r->ok || lane < 0 || lane >= bdm::kNumLanes || ! r->active[(size_t) lane]) return {};
    auto dir = woller().getChildFile ("Renders");
    auto f = uniqueFile (dir, laneFileName (lane), ".wav");   // never overwrite: Ableton may still use an older file
    return writeWav (f, r->lanes[(size_t) lane], r->sr) ? f : juce::File();
}

juce::File BrkProcessor::saveAll (juce::String& whereText)
{
    auto r = getResult();
    if (r == nullptr || ! r->ok) return {};
    auto userLib = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Ableton").getChildFile ("User Library");
    juce::File base;
    if (userLib.isDirectory())
    {
        base = userLib.getChildFile ("Samples").getChildFile ("Breakdown Mute");
        whereText = "User Library > Samples > Breakdown Mute";
    }
    else
    {
        base = woller().getChildFile ("Saved");
        whereText = "~/Music/WOLLER/Breakdown Mute/Saved";
    }
    juce::String src = getClipName (bdm::Music);
    if (src.isEmpty()) for (int k = 0; k < bdm::kNumSources && src.isEmpty(); ++k) src = getClipName (k);
    const auto folderName = safeName ((src.isEmpty() ? juce::String ("Breakdown") : src) + " BD " + juce::String (r->bars) + "bars "
                                      + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M"));
    auto dir = uniqueFile (base, folderName, "");
    if (! dir.createDirectory()) return {};
    int written = 0;
    for (int k = 0; k < bdm::kNumLanes; ++k)
        if (r->active[(size_t) k] && writeWav (dir.getChildFile (laneFileName (k) + ".wav"), r->lanes[(size_t) k], r->sr)) ++written;
    whereText << " > " << dir.getFileName() << " (" << written << " clips)";
    return written > 0 ? dir : juce::File();
}

// ================================================================ recipes
std::map<std::string, double> BrkProcessor::builtInRecipe (const juce::String& n) const
{
    if (n == "Standard") return {};
    if (n == "Quick Reset") return { { "template", 0 } };
    if (n == "Long Emotional") return { { "template", 2 }, { "gap", 2 }, { "kick.breathe", 0 }, { "hats.breathe", 0 }, { "music.breathe", 1 },
                                        { "pad.level", -5 }, { "pad.build", 0 }, { "snare.rise", 7 }, { "bass.tease", 2 }, { "sub.build", 1 } };
    if (n == "Hard Cut") return { { "order", 3 }, { "gap", 2 }, { "kick.breathe", 0 }, { "kick.build", 0 }, { "kick.rise", 3 }, { "snare.build", 2 },
                                  { "hats.breathe", 0 }, { "hats.build", 1 }, { "bass.out", 2 }, { "bass.tease", 0 }, { "music.throw", 0 },
                                  { "pad.level", -12 }, { "sub.build", 2 } };
    if (n == "Half-time") return { { "kick.breathe", 3 }, { "snare.breathe", 1 }, { "hats.breathe", 1 }, { "kick.build", 1 } };
    return {};
}

bool BrkProcessor::isBuiltInRecipe (const juce::String& n) const
{
    return juce::StringArray { "Standard", "Quick Reset", "Long Emotional", "Hard Cut", "Half-time" }.contains (n);
}

juce::StringArray BrkProcessor::getRecipeNames() const
{
    juce::StringArray names { "Standard", "Quick Reset", "Long Emotional", "Hard Cut", "Half-time" };
    juce::StringArray mine;
    for (auto& f : woller().getChildFile ("Recipes").findChildFiles (juce::File::findFiles, false, "*.bdrecipe"))
        if (! names.contains (f.getFileNameWithoutExtension())) mine.add (f.getFileNameWithoutExtension());
    mine.sortNatural();
    names.addArray (mine);
    return names;
}

bool BrkProcessor::saveRecipe (const juce::String& name)
{
    const auto n = safeName (name);
    if (n.isEmpty() || isBuiltInRecipe (n)) return false;
    juce::XmlElement xml ("BreakdownMuteRecipe");
    xml.setAttribute ("version", version());
    for (auto& p : bdm::allParams()) xml.setAttribute (idFor (p.key), getSetting (p.key));
    auto f = woller().getChildFile ("Recipes").getChildFile (n + ".bdrecipe");
    f.getParentDirectory().createDirectory();
    if (! xml.writeTo (f)) return false;
    currentRecipe = n;
    sendChangeMessage();
    return true;
}

bool BrkProcessor::loadRecipe (const juce::String& name)
{
    bdm::Settings s = bdm::Settings::defaults();
    if (isBuiltInRecipe (name))
        for (auto& kv : builtInRecipe (name)) s.set (kv.first, kv.second);
    else
    {
        auto xml = juce::XmlDocument::parse (woller().getChildFile ("Recipes").getChildFile (name + ".bdrecipe"));
        if (xml == nullptr) return false;
        for (auto& p : bdm::allParams())
            if (xml->hasAttribute (idFor (p.key).toString())) s.set (p.key, xml->getDoubleAttribute (idFor (p.key).toString()));
    }
    currentRecipe = name;
    applySettings (s);
    return true;
}

// ================================================================ Ableton set state
void BrkProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree st ("BreakdownMute");
    st.setProperty ("version", version(), nullptr);
    st.setProperty ("generated", generated, nullptr);
    st.setProperty ("recipe", currentRecipe, nullptr);
    st.setProperty ("selected", selectedLane, nullptr);
    st.setProperty ("looping", looping.load(), nullptr);
    st.appendChild (settings.createCopy(), nullptr);
    const juce::ScopedLock sl (clipLock);
    for (int k = 0; k < bdm::kNumSources; ++k)
    {
        auto& c = clips[(size_t) k];
        if (c.orig.getNumSamples() == 0) continue;
        // the clip audio is stored inside the set (as FLAC), so it comes back even if the file moves
        juce::MemoryBlock mb;
        {
            juce::FlacAudioFormat flac;
            auto* os = new juce::MemoryOutputStream (mb, false);
            std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (os, c.origSr, (unsigned int) c.orig.getNumChannels(), 24, {}, 0));
            if (w == nullptr) { delete os; continue; }
            w->writeFromAudioSampleBuffer (c.orig, 0, c.orig.getNumSamples());
        }
        juce::ValueTree lane ("Clip");
        lane.setProperty ("lane", k, nullptr);
        lane.setProperty ("name", c.name, nullptr);
        lane.setProperty ("path", c.path, nullptr);
        lane.setProperty ("flac", mb, nullptr);
        st.appendChild (lane, nullptr);
    }
    juce::MemoryOutputStream mos (dest, false);
    st.writeToStream (mos);
}

void BrkProcessor::setStateInformation (const void* data, int size)
{
    auto st = juce::ValueTree::readFromData (data, (size_t) size);
    if (! st.hasType ("BreakdownMute")) return;
    auto set = st.getChildWithName ("Settings");
    if (set.isValid())
    {
        bdm::Settings s = bdm::Settings::defaults();
        for (auto& p : bdm::allParams())
            if (set.hasProperty (idFor (p.key))) s.set (p.key, (double) set.getProperty (idFor (p.key)));
        for (auto& p : bdm::allParams()) settings.setProperty (idFor (p.key), s.get (p.key), nullptr);
    }
    currentRecipe = st.getProperty ("recipe", "Standard").toString();
    selectedLane = juce::jlimit (0, bdm::kNumLanes - 1, (int) st.getProperty ("selected", 0));
    looping = (bool) st.getProperty ("looping", false);
    {
        const juce::ScopedLock sl (clipLock);
        for (auto& c : clips) c = Clip();
    }
    for (auto lane : st)
    {
        if (! lane.hasType ("Clip")) continue;
        const int k = (int) lane.getProperty ("lane", -1);
        if (k < 0 || k >= bdm::kNumSources) continue;
        auto* mbv = lane.getProperty ("flac").getBinaryData();
        bool ok = false;
        if (mbv != nullptr && mbv->getSize() > 0)
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatReader> rd (flac.createReaderFor (new juce::MemoryInputStream (*mbv, false), true));
            if (rd != nullptr)
            {
                Clip c;
                c.origSr = rd->sampleRate;
                c.orig.setSize ((int) rd->numChannels, (int) rd->lengthInSamples);
                rd->read (&c.orig, 0, (int) rd->lengthInSamples, 0, true, true);
                c.name = lane.getProperty ("name").toString();
                c.path = lane.getProperty ("path").toString();
                {
                    const juce::ScopedLock sl (clipLock);
                    clips[(size_t) k] = std::move (c);
                }
                ok = true;
            }
        }
        if (! ok)
        {
            juce::String err;
            juce::File f (lane.getProperty ("path").toString());
            if (f.existsAsFile()) ok = loadFile (k, f, err);
        }
        if (ok) resampleClip (k);
    }
    generated = (bool) st.getProperty ("generated", false);
    requestRender();
    sendChangeMessage();
}

juce::AudioProcessorEditor* BrkProcessor::createEditor() { return new BrkEditor (*this); }

#if ! BRK_TEST_BUILD
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BrkProcessor(); }
#endif
