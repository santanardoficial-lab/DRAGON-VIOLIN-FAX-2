#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "BinaryData.h"
#include "Presets.h"
using namespace juce;

struct Zone { AudioBuffer<float> data; double rate = 44100; int root = 60, lo = 0, hi = 127, loVel = 0, hiVel = 127;
              float gain = 1; int ls = 0, le = 0; };
using Bank = std::vector<std::unique_ptr<Zone>>;

// Bucle con fundido cruzado, para que las notas largas no hagan clic.
static void makeLoop (Zone& z)
{
    const int n = z.data.getNumSamples();
    z.ls = int (n * .35); z.le = int (n * .88);
    const int x = jmin (int (z.rate * .25), z.ls, z.le - z.ls);
    for (int c = 0; c < z.data.getNumChannels(); ++c)
        for (int i = 0; i < x; ++i) {
            const float t = float (i) / float (x);
            auto* d = z.data.getWritePointer (c);
            d[z.le - x + i] = d[z.le - x + i] * std::cos (t * MathConstants<float>::halfPi)
                            + d[z.ls - x + i] * std::sin (t * MathConstants<float>::halfPi);
        }
}

static std::unique_ptr<Zone> readZone (std::unique_ptr<InputStream> in)
{
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (std::move (in)));
    if (r == nullptr || r->lengthInSamples < 2000) return {};
    auto z = std::make_unique<Zone>();
    const int n = (int) jmin (r->lengthInSamples, int64 (r->sampleRate * 20));
    z->rate = r->sampleRate;
    z->data.setSize (2, n);
    r->read (&z->data, 0, n, 0, true, true);
    makeLoop (*z);
    return z;
}

static Bank loadFactory (const String& sfzResource)
{
    Bank bank;
    int size = 0;
    auto resource = [&size] (const String& file) -> const char* {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (file == BinaryData::originalFilenames[i])
                return BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        return nullptr;
    };
    auto* sfz = resource (sfzResource);
    if (sfz == nullptr) return bank;
    for (auto line : StringArray::fromLines (String::fromUTF8 (sfz, size))) {
        if (! line.contains ("sample=")) continue;
        auto op = [&line] (const String& k, int d) {
            return line.contains (k + "=") ? line.fromFirstOccurrenceOf (k + "=", false, false).getIntValue() : d; };
        auto file = line.fromFirstOccurrenceOf ("sample=", false, false).upToFirstOccurrenceOf (".flac", true, false).trim();
        if (auto* d = resource (file))
            if (auto z = readZone (std::make_unique<MemoryInputStream> (d, (size_t) size, false))) {
                z->lo = op ("lokey", 0); z->hi = op ("hikey", 127); z->root = op ("pitch_keycenter", 60);
                z->loVel = op ("lovel", 0); z->hiVel = op ("hivel", 127);
                z->gain = Decibels::decibelsToGain ((float) op ("volume", 0));
                bank.push_back (std::move (z));
            }
    }
    return bank;
}

static const Zone* findZone (const Bank& b, int note, int vel)
{
    const Zone* best = nullptr; int score = 1 << 30;
    for (auto& z : b) {
        int s = std::abs (note - z->root) * 4 + (note < z->lo || note > z->hi ? 1000 : 0)
              + (vel < z->loVel || vel > z->hiVel ? 500 : 0);
        if (s < score) { score = s; best = z.get(); }
    }
    return best;
}

struct Osc { const Zone* z = nullptr; double pos = 0, ratio = 1; float gain = 0, l = 1, r = 1; };

struct Voice {
    Osc osc[5]; int note = -1; bool held = false, sustained = false, active = false;
    float env = 0, vel = 0; int stage = 0; double age = 0, glideSt = 0; uint32 order = 0;
};

class DragonProcessor : public AudioProcessor
{
public:
    DragonProcessor() : AudioProcessor (BusesProperties().withOutput ("Out", AudioChannelSet::stereo(), true)),
                        state (*this, nullptr, "DVFX", layout())
    {
        violin = loadFactory ("violin.sfz"); cello = loadFactory ("cello.sfz");
        setCurrentProgram (0);
    }
    static AudioProcessorValueTreeState::ParameterLayout layout()
    {
        AudioProcessorValueTreeState::ParameterLayout l;
        auto add = [&l] (const char* id, const char* name, float lo, float hi, float def, float mid = 0) {
            NormalisableRange<float> r (lo, hi);
            if (mid > 0) r.setSkewForCentre (mid);
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def));
        };
        add ("attack", "Attack", .001f, 4, .02f, .3f);  add ("volume", "Volume", 0, 1, .7f);
        add ("release", "Release", .01f, 8, .4f, 1);    add ("pitch", "Pitch", -12, 12, 0);
        add ("reverb", "Reverb", 0, 1, .25f);           add ("pan", "Pan", -1, 1, 0);
        add ("sustain", "Sustain", 0, 1, .8f);          add ("cutoff", "Filter", 200, 18000, 8000, 2500);
        add ("reso", "Resonance", .5f, 6, .7f);         add ("expr", "Expression", 0, 1, 1);
        return l;
    }
    float get (const char* id) const { return state.getRawParameterValue (id)->load(); }
    void set (const char* id, float v) { auto* p = state.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); }

    const String getName() const override { return "DRAGON VIOLIN FX"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8; }
    int getNumPrograms() override { return 24; }
    int getCurrentProgram() override { return program; }
    const String getProgramName (int i) override { return presets[jlimit (0, 23, i)].name; }
    void changeProgramName (int, const String&) override {}
    void setCurrentProgram (int i) override
    {
        program = jlimit (0, 23, i);
        auto& p = presets[program.load()];
        set ("attack", p.att); set ("release", p.rel); set ("sustain", p.sus); set ("cutoff", p.cut);
        set ("reso", p.res);   set ("reverb", p.rev);  set ("pitch", 0);       set ("pan", 0);
    }
    bool isBusesLayoutSupported (const BusesLayout& b) const override { return b.getMainOutputChannelSet() == AudioChannelSet::stereo(); }

    void prepareToPlay (double sr, int block) override
    {
        fs = sr;
        dsp::ProcessSpec spec { sr, (uint32) jmax (block, 32), 2 };
        lp.prepare (spec); hp.prepare (spec); chorus.prepare (spec); reverb.prepare (spec);
        lp.setType (dsp::StateVariableTPTFilterType::lowpass);
        hp.setType (dsp::StateVariableTPTFilterType::highpass);
        delay.setSize (2, int (sr)); delay.clear(); delayPos = 0;
        for (auto& v : voices) v.active = false;
        lastNote = -1; pedal = false; bend = 0; wheel = 0; gain.reset (sr, .02); lp.reset(); hp.reset(); chorus.reset(); reverb.reset();
    }
    void releaseResources() override {}

    void processBlock (AudioBuffer<float>& out, MidiBuffer& midi) override
    {
        ScopedNoDenormals nd;
        out.clear();
        keyboard.processNextMidiBuffer (midi, 0, out.getNumSamples(), true);
        const Preset& p = presets[program.load()];
        int done = 0;
        for (const auto m : midi) {
            render (out, done, m.samplePosition - done, p);
            done = m.samplePosition;
            handle (m.getMessage(), p);
        }
        render (out, done, out.getNumSamples() - done, p);
        effects (out, p);
    }

    void handle (const MidiMessage& m, const Preset& p)
    {
        if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getVelocity(), p);
        else if (m.isNoteOff()) {
            for (auto& v : voices)
                if (v.active && v.held && v.note == m.getNoteNumber()) {
                    v.held = false;
                    if (pedal) v.sustained = true; else v.stage = 2;
                }
        }
        else if (m.isPitchWheel()) bend = (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
        else if (m.isController()) {
            const int c = m.getControllerNumber(), val = m.getControllerValue();
            if (c == 1)  wheel = val / 127.0f;
            if (c == 11) set ("expr", val / 127.0f);
            if (c == 64) {
                pedal = val >= 64;
                if (! pedal) for (auto& v : voices) if (v.sustained) { v.sustained = false; v.stage = 2; }
            }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) for (auto& v : voices) v.active = false;
    }

    void noteOn (int note, int velocity, const Preset& p)
    {
        Voice* v = nullptr;
        for (auto& c : voices) if (! c.active) { v = &c; break; }
        if (v == nullptr) v = &*std::min_element (std::begin (voices), std::end (voices),
                                                  [] (const Voice& a, const Voice& b) { return a.order < b.order; });
        *v = {};
        v->active = v->held = true; v->note = note; v->order = ++counter;
        v->vel = (.25f + .75f * velocity / 127.0f) * (p.sus == 0 ? 2.0f : 1.0f);
        v->glideSt = (p.glide > 0 && lastNote >= 0) ? lastNote - note : 0;
        lastNote = note;
        const bool custom = ! user.empty();
        int k = 0;
        auto add = [&] (const Bank& bank, int semis, float cents, float g, float pan) {
            if (auto* z = findZone (bank, note + semis, velocity)) {
                auto& o = v->osc[k++];
                o.z = z; o.gain = g * z->gain;
                o.ratio = std::pow (2.0, (note + semis - z->root + cents / 100.0) / 12.0) * z->rate / fs;
                o.l = jmin (1.0f, 1.0f - pan); o.r = jmin (1.0f, 1.0f + pan);
                o.pos = p.reverse > 0 ? jmin (z->le - 1.0, z->rate * 2.5 * o.ratio * fs / z->rate) : (p.sus == 0 ? z->rate * .25 : 0);
            }
        };
        const Bank& main = custom ? user : violin;
        add (main, 0, 0, 1, p.detune > 0 ? -.2f : 0);
        if (p.detune > 0) add (main, 0, p.detune, .7f, .7f);
        if (p.low > 0)    add (! custom && p.cello > 0 ? cello : main, -12, -4, p.low, 0);
        if (p.high > 0)   add (main, 12, 3, p.high, -.5f);
    }

    void render (AudioBuffer<float>& out, int start, int num, const Preset& p)
    {
        if (num <= 0) return;
        const float att = get ("attack"), rel = get ("release"), sus = get ("sustain");
        const float aInc = float (1 / (att * fs));
        const float dCoef = std::exp (float (-4.6 / (p.dec * fs)));
        const float rCoef = std::exp (float (-6.9 / (rel * fs)));
        const float tune = get ("pitch") + bend;
        auto* L = out.getWritePointer (0); auto* R = out.getWritePointer (1);

        for (auto& v : voices) {
            if (! v.active) continue;
            double mod = 1;
            for (int i = start; i < start + num; ++i) {
                if ((i - start) % 16 == 0) {   // modulacion de tono
                    const double t = v.age;
                    double st = tune + v.glideSt * (p.glide > 0 ? std::exp (-t / (p.glide * .5)) : 0);
                    st += (p.vib + wheel * .5) * std::sin (MathConstants<double>::twoPi * 5.6 * t) * jmin (1.0, t * 2);
                    // rise < 0: sube hasta la nota; rise > 0: cae desde arriba
                    if (p.riseT > 0) st += p.rise * jmax (0.0, 1.0 - t / p.riseT);
                    mod = std::pow (2.0, st / 12.0);
                }
                if (v.stage == 0)      { v.env += aInc; if (v.env >= 1) { v.env = 1; v.stage = 1; } }
                else if (v.stage == 1)   v.env = sus + (v.env - sus) * dCoef;
                else                     v.env *= rCoef;

                float l = 0, r = 0; bool playing = false;
                for (auto& o : v.osc) {
                    if (o.z == nullptr) continue;
                    const int n = (int) o.pos;
                    if (n < 0 || n + 1 >= o.z->data.getNumSamples()) { o.z = nullptr; continue; }
                    const float f = float (o.pos - n);
                    const float* a = o.z->data.getReadPointer (0); const float* b = o.z->data.getReadPointer (1);
                    l += (a[n] + f * (a[n + 1] - a[n])) * o.gain * o.l;
                    r += (b[n] + f * (b[n + 1] - b[n])) * o.gain * o.r;
                    playing = true;
                    if (p.reverse > 0) o.pos -= o.ratio * mod;
                    else { o.pos += o.ratio * mod; if (o.pos >= o.z->le) o.pos -= o.z->le - o.z->ls; }
                }
                if (p.noise > 0) { const float nz = (random.nextFloat() - .5f) * p.noise; l += nz; r += nz; }
                const float g = v.env * v.vel * .22f;
                L[i] += l * g; R[i] += r * g;
                v.age += 1 / fs;
                if (! playing || (v.stage > 0 && v.env < 1.0e-4f)) { v.active = false; break; }
            }
        }
    }

    void effects (AudioBuffer<float>& out, const Preset& p)
    {
        const int n = out.getNumSamples();
        auto* L = out.getWritePointer (0); auto* R = out.getWritePointer (1);
        const float drive = 1 + p.drive * 14, comp = 1 / std::sqrt (drive);
        for (int i = 0; i < n; ++i) {
            const float t = p.trem > 0 ? 1 - p.trem * (.5f + .5f * std::sin (float (tremPhase))) : 1.0f;
            tremPhase = std::fmod (tremPhase + MathConstants<double>::twoPi * p.tremHz / fs, MathConstants<double>::twoPi);
            if (p.drive > 0) { L[i] = std::tanh (L[i] * drive) * comp; R[i] = std::tanh (R[i] * drive) * comp; }
            L[i] *= t; R[i] *= t;
        }
        dsp::AudioBlock<float> block (out);
        dsp::ProcessContextReplacing<float> ctx (block);
        const float nyq = float (fs * .45);
        lp.setCutoffFrequency (jmin (nyq, get ("cutoff"))); lp.setResonance (get ("reso"));
        hp.setCutoffFrequency (p.hp);
        lp.process (ctx); hp.process (ctx);
        if (p.chorus > 0) { chorus.setRate (.8f); chorus.setDepth (.3f); chorus.setCentreDelay (9); chorus.setMix (p.chorus); chorus.process (ctx); }

        const int len = delay.getNumSamples(), time = int (fs * .375);
        for (int i = 0; i < n; ++i) {   // delay ping-pong
            const int rd = (delayPos - time + len) % len;
            const float dl = delay.getSample (0, rd), dr = delay.getSample (1, rd);
            delay.setSample (0, delayPos, L[i] * p.delay + dr * .4f);
            delay.setSample (1, delayPos, dl * .6f);
            L[i] += dl; R[i] += dr;
            delayPos = (delayPos + 1) % len;
        }
        dsp::Reverb::Parameters rp;
        rp.roomSize = p.room; rp.wetLevel = get ("reverb") * .7f; rp.dryLevel = .8f - get ("reverb") * .3f; rp.damping = .4f;
        reverb.setParameters (rp); reverb.process (ctx);

        const float vol = get ("volume"), pan = get ("pan");
        gain.setTargetValue (vol * vol * 2 * get ("expr"));
        for (int i = 0; i < n; ++i) {
            const float g = gain.getNextValue();
            L[i] = std::tanh (L[i] * g * jmin (1.0f, 1 - pan));
            R[i] = std::tanh (R[i] * g * jmin (1.0f, 1 + pan));
        }
    }

    // Carga WAV propios. La nota raiz se toma del nombre (p. ej. "violin_A4.wav"); si no hay, C4.
    int loadUserFiles (const StringArray& paths)
    {
        Bank bank;
        for (auto& path : paths) {
            File f (path);
            auto in = f.createInputStream();
            if (in == nullptr) continue;
            if (auto z = readZone (std::move (in))) {
                auto name = f.getFileNameWithoutExtension().toUpperCase();
                for (int i = name.length() - 2; i >= 0; --i) {
                    int semi = String ("C D EF G A B").indexOfChar (name[i]), j = i + 1;
                    if (semi < 0 || name[i] == ' ') continue;
                    if (name[j] == '#') { ++semi; ++j; }
                    if (CharacterFunctions::isDigit (name[j])) { z->root = 12 * (name[j] - '0' + 1) + semi; break; }
                }
                bank.push_back (std::move (z));
            }
        }
        if (bank.empty() && ! paths.isEmpty()) return 0;
        suspendProcessing (true);
        { const ScopedLock sl (getCallbackLock()); for (auto& v : voices) v = {}; user.swap (bank); }
        suspendProcessing (false);
        userPaths = paths;
        return (int) user.size();
    }

    void getStateInformation (MemoryBlock& d) override
    {
        auto t = state.copyState();
        t.setProperty ("program", program.load(), nullptr);
        t.setProperty ("wavs", userPaths.joinIntoString ("\n"), nullptr);
        if (auto x = t.createXml()) copyXmlToBinary (*x, d);
    }
    void setStateInformation (const void* d, int n) override
    {
        if (auto x = getXmlFromBinary (d, n)) {
            auto t = ValueTree::fromXml (*x);
            program = jlimit (0, 23, (int) t.getProperty ("program", 0));
            loadUserFiles (StringArray::fromLines (t.getProperty ("wavs", "").toString()));
            state.replaceState (t);
        }
    }
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;

    AudioProcessorValueTreeState state;
    MidiKeyboardState keyboard;
    Bank violin, cello, user;

private:
    std::atomic<int> program { 0 };
    StringArray userPaths;
    Voice voices[32];
    double fs = 44100, tremPhase = 0;
    float bend = 0, wheel = 0; bool pedal = false; int lastNote = -1, delayPos = 0; uint32 counter = 0;
    Random random;
    dsp::StateVariableTPTFilter<float> lp, hp;
    dsp::Chorus<float> chorus;
    dsp::Reverb reverb;
    AudioBuffer<float> delay;
    SmoothedValue<float> gain;
};

static const Colour red (0xffd9121c), ink (0xff17171b);

struct DragonLook : LookAndFeel_V4 {
    DragonLook() {
        setColour (TextButton::buttonColourId, Colour (0xff26262c));
        setColour (TextButton::buttonOnColourId, red);
        setColour (TextButton::textColourOffId, Colour (0xffe8e8ee));
        setColour (Label::textColourId, ink);
    }
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&) override {
        const float d = (float) jmin (w, h) - 6, cx = x + w * .5f, cy = y + h * .5f, a = a0 + pos * (a1 - a0);
        Rectangle<float> r (cx - d / 2, cy - d / 2, d, d);
        g.setColour (red.withAlpha (.3f)); g.fillEllipse (r.expanded (3));
        g.setColour (ink); g.fillEllipse (r);
        Path arc; arc.addCentredArc (cx, cy, d / 2 - 3, d / 2 - 3, 0, a0, a, true);
        g.setColour (red.brighter (.2f)); g.strokePath (arc, PathStrokeType (3));
        auto cap = r.reduced (d * .16f);
        g.setGradientFill (ColourGradient (Colours::white, cap.getX(), cap.getY(), Colour (0xff77777f), cap.getRight(), cap.getBottom(), false));
        g.fillEllipse (cap);
        g.setColour (ink);
        g.drawLine (cx, cy, cx + std::sin (a) * d * .32f, cy - std::cos (a) * d * .32f, 2.5f);
    }
    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&) override {
        const float cx = x + w * .5f;
        g.setColour (ink); g.fillRoundedRectangle (cx - 3, (float) y, 6, (float) h, 3);
        g.setColour (red); g.fillRect (cx - 1.5f, pos, 3.0f, y + h - pos);
        g.setColour (Colour (0xff222228)); g.fillRoundedRectangle (cx - 14, pos - 9, 28, 18, 4);
        g.setColour (red.brighter (.3f)); g.fillRect (cx - 11, pos - 2, 22.0f, 4.0f);
    }
};

class DragonEditor : public AudioProcessorEditor
{
public:
    explicit DragonEditor (DragonProcessor& proc) : AudioProcessorEditor (proc), p (proc),
        keys (proc.keyboard, MidiKeyboardComponent::horizontalKeyboard)
    {
        setLookAndFeel (&look);
        art = ImageCache::getFromMemory (BinaryData::art_jpg, BinaryData::art_jpgSize);
        addAndMakeVisible (canvas);
        const char* ids[]   = { "attack", "volume", "release", "sustain", "pitch", "reverb", "pan", "cutoff", "reso", "expr" };
        const char* names[] = { "Attack", "Volume", "Release", "Sustain", "Pitch", "Reverb", "Pan", "Filtro", "Resonancia", "Expression" };
        for (int i = 0; i < 10; ++i) {
            const bool fader = i < 4;
            auto& s = sliders[i]; auto& l = labels[i];
            s.setSliderStyle (fader ? Slider::LinearVertical : Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
            s.setPopupDisplayEnabled (true, false, this);
            canvas.addAndMakeVisible (s);
            att[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.state, ids[i], s);
            l.setText (names[i], dontSendNotification);
            l.setJustificationType (Justification::centred);
            canvas.addAndMakeVisible (l);
            const int x = fader ? 30 + i * 85 : 385 + (i - 4) * 135;
            s.setBounds (x, 552, fader ? 60 : 100, 108);
            l.setBounds (x - 10, 662, (fader ? 60 : 100) + 20, 20);
        }
        const char* cats[] = { "HIP HOP", "CINEMA", "CHETRAS", "VIOLIN FX" };
        for (int c = 0; c < 4; ++c) {
            tabs[c].setButtonText (cats[c]);
            tabs[c].onClick = [this, c] { category = c; refresh(); };
            tabs[c].setBounds (832 + c * 90, 8, 88, 34);
            canvas.addAndMakeVisible (tabs[c]);
        }
        for (int i = 0; i < 6; ++i) {
            buttons[i].onClick = [this, i] { p.setCurrentProgram (category * 6 + i); refresh(); };
            buttons[i].setBounds (832, 52 + i * 66, 358, 60);
            canvas.addAndMakeVisible (buttons[i]);
        }
        load.setButtonText ("Cargar WAV...");
        factory.setButtonText ("Sonidos originales");
        load.setBounds (832, 460, 178, 36); factory.setBounds (1012, 460, 178, 36);
        load.onClick = [this] {
            chooser = std::make_unique<FileChooser> ("Elige uno o varios WAV", File(), "*.wav");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                                  | FileBrowserComponent::canSelectMultipleItems, [this] (const FileChooser& fc) {
                StringArray paths;
                for (auto& f : fc.getResults()) paths.add (f.getFullPathName());
                if (! paths.isEmpty()) load.setButtonText ("WAV cargados: " + String (p.loadUserFiles (paths)));
            });
        };
        factory.onClick = [this] { p.loadUserFiles ({}); load.setButtonText ("Cargar WAV..."); };
        canvas.addAndMakeVisible (load); canvas.addAndMakeVisible (factory);
        keys.setAvailableRange (36, 96); keys.setKeyWidth (1200.0f / 36); keys.setScrollButtonsVisible (false);
        keys.setOctaveForMiddleC (4);
        keys.setColour (MidiKeyboardComponent::keyDownOverlayColourId, red);
        keys.setBounds (0, 690, 1200, 110);
        canvas.addAndMakeVisible (keys);
        canvas.owner = this;
        category = p.getCurrentProgram() / 6;
        refresh();
        setResizable (true, true);
        setResizeLimits (720, 480, 1800, 1200);
        getConstrainer()->setFixedAspectRatio (1.5);
        setSize (1200, 800);
    }
    ~DragonEditor() override { setLookAndFeel (nullptr); }
    void resized() override {
        canvas.setBounds (0, 0, 1200, 800);
        canvas.setTransform (AffineTransform::scale (getWidth() / 1200.0f));
    }
private:
    struct Canvas : Component {
        DragonEditor* owner = nullptr;
        void paint (Graphics& g) override {
            g.fillAll (Colour (0xffd9d9df));
            if (owner == nullptr) return;
            g.drawImage (owner->art, Rectangle<float> (0, 0, 824, 503), RectanglePlacement::stretchToFit);
            g.setColour (ink); g.fillRect (824, 0, 376, 505);
            g.setGradientFill (ColourGradient (Colour (0xfff4f4f7), 0, 505, Colour (0xffb4b4bd), 0, 690, false));
            g.fillRect (0, 505, 1200, 185);
            g.setColour (red); g.fillRect (0, 503, 1200, 4);
            g.setColour (ink); g.setFont (Font (FontOptions (17.0f, Font::bold)));
            g.drawText ("DRAGON VIOLIN FX  |  " + owner->p.getProgramName (owner->p.getCurrentProgram()),
                        30, 516, 800, 24, Justification::left);
        }
    };
    void refresh() {
        for (int c = 0; c < 4; ++c) tabs[c].setToggleState (c == category, dontSendNotification);
        for (int i = 0; i < 6; ++i) {
            buttons[i].setButtonText (p.getProgramName (category * 6 + i));
            buttons[i].setToggleState (category * 6 + i == p.getCurrentProgram(), dontSendNotification);
        }
        canvas.repaint();
    }
    DragonProcessor& p;
    DragonLook look;
    Image art;
    Canvas canvas;
    Slider sliders[10]; Label labels[10];
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> att[10];
    TextButton tabs[4], buttons[6], load, factory;
    std::unique_ptr<FileChooser> chooser;
    MidiKeyboardComponent keys;
    int category = 0;
};

AudioProcessorEditor* DragonProcessor::createEditor() { return new DragonEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DragonProcessor(); }
