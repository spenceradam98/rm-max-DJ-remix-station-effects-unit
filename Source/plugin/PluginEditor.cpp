#include "PluginEditor.h"

using namespace juce;

namespace
{
constexpr float kStart = MathConstants<float>::pi * -0.78f, kEnd = MathConstants<float>::pi * 0.78f;
const float kScales[] = { 0.75f, 1.0f, 1.25f, 1.5f };
}

// ============================================================================ X-PAD strip
void XPadStrip::paint (Graphics& g)
{
    const auto& t = theme();
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto& st = proc.getStatus();
    const bool active = st.xpadActive.load();
    const int zone = ss::xpadZone (proc.getParam ("xPos"));
    const Colour led = sectionColour (2);

    g.setColour (t.finish == Theme::Flat ? t.panel2 : Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r, 6.0f);
    const float zw = r.getWidth() / ss::kNumXPadZones;
    for (int z = 0; z < ss::kNumXPadZones; ++z)
    {
        auto zr = Rectangle<float> (r.getX() + zw * (float) z, r.getY(), zw, r.getHeight()).reduced (2.0f);
        const bool lit = z == zone;
        if (lit)
        {
            g.setColour (led.withAlpha (active ? 0.75f : 0.22f));
            g.fillRoundedRectangle (zr, 4.0f);
        }
        g.setColour (t.edge);
        if (z > 0) g.drawVerticalLine ((int) zr.getX() - 2, r.getY() + 6, r.getBottom() - 6);
        g.setColour (lit && active ? Colours::white : (t.finish == Theme::Flat ? t.text : t.dim.brighter (0.4f)));
        g.setFont (Font (FontOptions (16.0f, Font::bold)));
        g.drawText (ss::xpadZoneName (z), zr, Justification::centred);
    }
    g.setColour (t.finish == Theme::Neon ? led : t.edge);
    g.drawRoundedRectangle (r, 6.0f, t.finish == Theme::Neon ? 1.6f : 1.2f);
    // finger position
    const float x = r.getX() + r.getWidth() * proc.getParam ("xPos");
    g.setColour ((active ? Colours::white : t.dim).withAlpha (0.8f));
    g.fillRoundedRectangle (x - 2.0f, r.getY() + 3, 4.0f, r.getHeight() - 6, 2.0f);
}

void XPadStrip::setPos (const MouseEvent& e)
{
    proc.setParam ("xPos", jlimit (0.0f, 0.999f, (float) e.x / (float) getWidth()));
}

void XPadStrip::mouseDown (const MouseEvent& e)
{
    touching = true;
    setPos (e);
    proc.setParam ("xTouch", 1.0f);
    repaint();
}

void XPadStrip::mouseDrag (const MouseEvent& e) { setPos (e); repaint(); }

void XPadStrip::mouseUp (const MouseEvent&)
{
    touching = false;
    proc.setParam ("xTouch", 0.0f);
    repaint();
}

// ============================================================================ release lever
Rectangle<float> ReleaseLever::slot() const { return getLocalBounds().toFloat().reduced (20.0f, getHeight() * 0.5f - 7.0f); }

void ReleaseLever::paint (Graphics& g)
{
    const auto& t = theme();
    const auto s = slot();
    const float v = proc.getParam ("lever");
    const Colour led = sectionColour (3);
    g.setColour (Colours::black.withAlpha (t.finish == Theme::Flat ? 0.15f : 0.6f));
    g.fillRoundedRectangle (s, 7.0f);
    g.setColour (t.edge);
    g.drawRoundedRectangle (s, 7.0f, 1.0f);
    // travel marks
    g.setColour (t.dim);
    for (int i = 0; i <= 8; ++i)
    {
        const float x = s.getX() + s.getWidth() * (float) i / 8.0f;
        g.drawVerticalLine ((int) x, s.getBottom() + 4, s.getBottom() + (i % 4 == 0 ? 12.0f : 8.0f));
    }
    // lit travel
    if (v > 0.001f)
    {
        g.setColour (led.withAlpha (0.6f));
        g.fillRoundedRectangle (s.withWidth (s.getWidth() * v), 7.0f);
    }
    // handle
    const float hx = s.getX() + s.getWidth() * v;
    auto h = Rectangle<float> (34.0f, (float) getHeight() - 8.0f).withCentre ({ hx, s.getCentreY() });
    ColourGradient grad (t.knobCap, h.getX(), h.getY(), t.knob, h.getX(), h.getBottom(), false);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (h.translated (0, 3), 6.0f);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (h, 6.0f);
    g.setColour (v > 0.04f ? led : t.edge);
    g.drawRoundedRectangle (h, 6.0f, 1.5f);
    g.setColour (t.dim);
    for (int i = -1; i <= 1; ++i) g.drawVerticalLine ((int) (h.getCentreX() + (float) i * 6.0f), h.getY() + 8, h.getBottom() - 8);
}

void ReleaseLever::mouseDown (const MouseEvent& e)
{
    const auto s = slot();
    const float hx = s.getX() + s.getWidth() * proc.getParam ("lever");
    grabOffset = std::abs ((float) e.x - hx) < 20.0f ? (float) e.x - hx : 0.0f;
    mouseDrag (e);
}

void ReleaseLever::mouseDrag (const MouseEvent& e)
{
    const auto s = slot();
    proc.setParam ("lever", jlimit (0.0f, 1.0f, ((float) e.x - grabOffset - s.getX()) / s.getWidth()));
    repaint();
}

void ReleaseLever::mouseUp (const MouseEvent&)
{
    proc.setParam ("lever", 0.0f);   // the lever springs back: the track returns
    repaint();
}

// ============================================================================ content
SceneStationContent::Knob& SceneStationContent::addKnob (const String& id, const String& label, bool bipolar, bool big)
{
    auto k = std::make_unique<Knob>();
    k->label = label;
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    k->slider.setRotaryParameters (kStart, kEnd, true);
    k->slider.setPopupDisplayEnabled (true, true, this);
    k->slider.getProperties().set ("bipolar", bipolar);
    k->slider.getProperties().set ("big", big);
    k->attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);
    if (bipolar) k->slider.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (k->slider);
    knobs.push_back (std::move (k));
    return *knobs.back();
}

TextButton& SceneStationContent::addButton (const String& text, Colour led, bool pad)
{
    auto b = std::make_unique<TextButton> (text);
    b->getProperties().set ("led", (int64) led.getARGB());
    b->getProperties().set ("pad", pad);
    addAndMakeVisible (*b);
    buttons.push_back (std::move (b));
    return *buttons.back();
}

void SceneStationContent::attachToggle (TextButton& b, const String& id)
{
    b.setClickingTogglesState (true);
    buttonAttachments.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b));
}

SceneStationContent::SceneStationContent (SceneStationProcessor& p) : proc (p), strip (p), lever (p)
{
    setLookAndFeel (&lnf);
    lnf.setTheme (themeByName (proc.themeName));
    strip.theme = [this]() -> const Theme& { return lnf.theme(); };
    lever.theme = [this]() -> const Theme& { return lnf.theme(); };

    // ---- header
    {
        const auto& ps = ss::factoryPresets();
        String lastCat;
        for (int i = 0; i < (int) ps.size(); ++i)
        {
            if (lastCat != ps[(size_t) i].category) { presetBox.addSectionHeading (ps[(size_t) i].category); lastCat = ps[(size_t) i].category; }
            presetBox.addItem (ps[(size_t) i].name, i + 1);
        }
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
        presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
        presetBox.setTooltip ("Settings: sets up effect choices and sub parameters; knobs stay at rest");
    }
    for (int i = 0; i < (int) allThemes().size(); ++i) themeBox.addItem (allThemes()[(size_t) i].name, i + 1);
    themeBox.setText (lnf.theme().name, dontSendNotification);
    themeBox.onChange = [this] { applyTheme (themeBox.getText()); };
    for (int i = 0; i < 4; ++i) sizeBox.addItem (String (roundToInt (kScales[i] * 100)) + "%", i + 1);
    {
        int sel = 2;
        for (int i = 0; i < 4; ++i) if (std::abs (kScales[i] - proc.uiScale) < 0.01f) sel = i + 1;
        sizeBox.setSelectedId (sel, dontSendNotification);
    }
    sizeBox.onChange = [this] { if (onScaleChange) onScaleChange (kScales[jlimit (0, 3, sizeBox.getSelectedId() - 1)]); };
    midiBox.addItem ("MIDI Omni", 1);
    for (int c = 1; c <= 16; ++c) midiBox.addItem ("MIDI Ch " + String (c), c + 1);
    midiAttach = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "midiCh", midiBox);
    midiBox.setTooltip ("MIDI channel for the unit's MIDI map (CC 0-10 for knobs and lever, notes 0-32 for buttons; GM drum notes 36/38/39/42 play the pads)");
    for (auto* c : { &presetBox, &themeBox, &sizeBox, &midiBox }) addAndMakeVisible (c);

    // ---- levels
    input = &addKnob ("input", "LEVEL");
    output = &addKnob ("output", "LEVEL");
    connection = &addButton ("SEND/RETURN", sectionColour (4));
    connection->onClick = [this] { proc.setParam ("connection", proc.getParam ("connection") > 0.5f ? 0.0f : 1.0f); };
    connection->setTooltip ("CONNECTION: SEND/RETURN (-10 dB) for an effects loop, MASTER (+4 dB) between mixer and amp");

    // ---- BPM
    autoTap = &addButton ("AUTO", sectionColour (4));
    autoTap->onClick = [this] { proc.setParam ("bpmMode", proc.getParam ("bpmMode") > 0.5f ? 0.0f : 1.0f); };
    autoTap->setTooltip ("AUTO measures the tempo from the input (70-180 BPM). Press for TAP mode.");
    tap = &addButton ("TAP", sectionColour (4));
    tap->setTriggeredOnMouseDown (true);
    tap->onClick = [this] { proc.setParam ("bpmMode", 1.0f); proc.postEvent (ss::EventType::Tap); };
    tap->setTooltip ("Tap at least twice in quarter notes");
    nudgeDown = &addButton ("NUDGE -", sectionColour (4));
    nudgeUp = &addButton ("NUDGE +", sectionColour (4));
    for (auto* b : { nudgeDown, nudgeUp })
    {
        const int dir = b == nudgeUp ? 1 : -1;
        b->onStateChange = [this, b, dir] {
            const bool down = b->isDown();
            if (down != (bool) b->getProperties()["wasDown"])
            {
                b->getProperties().set ("wasDown", down);
                proc.postEvent (ss::EventType::Nudge, down ? dir : 0);
            }
        };
        b->setTooltip ("Hold to push the X-PAD timing ahead or behind");
    }
    quantize = &addButton ("QUANTIZE", sectionColour (4));
    attachToggle (*quantize, "quantize");
    quantize->setTooltip ("Locks X-PAD repeats, ISOLATE trans/roll and the overdub loop to the beat");
    host = &addButton ("HOST SYNC", sectionColour (4));
    attachToggle (*host, "followHost");
    host->setTooltip ("Use the DAW's tempo and beat position when it provides them");

    // ---- FX SOURCE
    srcInput = &addButton ("INPUT", sectionColour (0));
    srcXPad = &addButton ("X-PAD", sectionColour (2));
    attachToggle (*srcInput, "srcInput");
    attachToggle (*srcXPad, "srcXPad");
    srcInput->setTooltip ("FX SOURCE: send the track through the effects");
    srcXPad->setTooltip ("FX SOURCE: send the X-PAD sounds through the effects");

    // ---- SCENE FX
    for (int i = 0; i < ss::kNumScenes; ++i)
    {
        auto& b = addButton (ss::sceneName ((ss::SceneType) (i + 1)), sceneColour (i + 1));
        b.onClick = [this, i] {
            const int cur = (int) proc.getParam ("scene");
            proc.setParam ("scene", cur == i + 1 ? 0.0f : (float) (i + 1));
        };
        sceneButtons[(size_t) i] = &b;
    }
    sceneKnob = &addKnob ("sceneAmt", "SCENE FX", false, true);
    sub1 = &addKnob ("sub1", "SUB PARAMETER 1");
    sub2 = &addKnob ("sub2", "SUB PARAMETER 2");
    sceneKnob->slider.setTooltip ("Fully left = dry. Turn right to build the effect up");

    // ---- ISOLATE FX
    for (int i = 0; i < 4; ++i)
    {
        auto& b = addButton (ss::isolateName ((ss::IsolateMode) (i + 1)), sectionColour (1));
        b.onClick = [this, i] {
            const int cur = (int) proc.getParam ("isolate");
            proc.setParam ("isolate", cur == i + 1 ? 0.0f : (float) (i + 1));
        };
        isoButtons[(size_t) i] = &b;
    }
    hi = &addKnob ("isoHi", "HI", true);
    mid = &addKnob ("isoMid", "MID", true);
    low = &addKnob ("isoLow", "LOW", true);
    for (auto* k : { hi, mid, low }) k->slider.getProperties().set ("tint", (int64) sectionColour (1).getARGB());

    // ---- X-PAD FX
    for (int d = 0; d <= ss::kNumDrums; ++d)
    {
        auto& b = addButton (ss::xsoundName ((ss::XSound) d), sectionColour (2), true);
        b.setTriggeredOnMouseDown (true);
        b.getProperties().set ("fontSize", 14.0f);
        b.onClick = [this, d] {
            if (d < ss::kNumDrums && deleteArmed)
            {
                proc.postEvent (ss::EventType::Delete, d);
                deleteArmed = false;
                return;
            }
            proc.setParam ("xsound", (float) d);
            if (d < ss::kNumDrums) proc.postEvent (ss::EventType::Hit, d);
        };
        padButtons[(size_t) d] = &b;
    }
    padButtons[ss::kNumDrums]->setTooltip ("ROLL: touch the X-PAD strip to loop the track at the strip's beat value");
    hold = &addButton ("HOLD (MUTE)", sectionColour (2));
    attachToggle (*hold, "hold");
    hold->setTooltip ("HOLD keeps the X-PAD effect going after you let go. In overdub, pads toggle MUTE for their sound while HOLD is lit.");
    overdub = &addButton ("OVERDUB", sectionColour (3));
    overdub->onClick = [this] { proc.postEvent (ss::EventType::Overdub); };
    overdub->setTooltip ("Records pad hits into a 4-beat loop. Press again to stop and erase it.");
    del = &addButton ("DELETE", sectionColour (3));
    del->onClick = [this] { deleteArmed = ! deleteArmed; };
    del->setTooltip ("Press DELETE, then a pad, to erase that sound from the overdub loop");
    bank = &addButton ("BANK", sectionColour (2));
    bank->onClick = [this] { showBankMenu(); };
    bank->setTooltip ("Load your own WAV or AIFF sample for each pad (up to 16 s)");
    pitch = &addKnob ("pitch", "PITCH", true);
    xLevel = &addKnob ("xLevel", "X-PAD LEVEL");
    for (auto* k : { pitch, xLevel }) k->slider.getProperties().set ("tint", (int64) sectionColour (2).getARGB());
    addAndMakeVisible (strip);

    // ---- RELEASE FX
    for (int i = 0; i < 3; ++i)
    {
        auto& b = addButton (ss::releaseName ((ss::ReleaseType) i), sectionColour (3));
        b.onClick = [this, i] { proc.setParam ("release", (float) i); };
        releaseButtons[(size_t) i] = &b;
    }
    addAndMakeVisible (lever);
    lever.setTooltip ("Pull to release the track into the effect; let go and the track comes back and the other effects switch off");

    applyTheme (lnf.theme().name);
    setSize (W, H);
    startTimerHz (30);
}

SceneStationContent::~SceneStationContent() { setLookAndFeel (nullptr); }

void SceneStationContent::applyTheme (const String& name)
{
    lnf.setTheme (themeByName (name));
    proc.themeName = lnf.theme().name;
    sendLookAndFeelChange();
    repaint();
}

void SceneStationContent::showBankMenu()
{
    PopupMenu m;
    for (int d = 0; d < ss::kNumDrums; ++d)
    {
        const String cur = proc.sampleName (d);
        m.addItem (d * 2 + 1, String ("Load ") + ss::xsoundName ((ss::XSound) d) + " sample..." + (cur.isEmpty() ? String() : "  (" + cur + ")"));
        m.addItem (d * 2 + 2, String ("Use built-in ") + ss::xsoundName ((ss::XSound) d), cur.isNotEmpty());
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (bank), [this] (int r) {
        if (r <= 0) return;
        const int d = (r - 1) / 2;
        if ((r - 1) % 2 == 1) { proc.loadSample (d, File()); repaint(); return; }
        chooser = std::make_unique<FileChooser> ("Load a sample", File(), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, d] (const FileChooser& fc) {
            const auto f = fc.getResult();
            if (f == File()) return;
            const auto err = proc.loadSample (d, f);
            if (err.isNotEmpty())
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Couldn't load the sample", err);
            repaint();
        });
    });
}

void SceneStationContent::timerCallback()
{
    const auto& st = proc.getStatus();
    const int scene = (int) proc.getParam ("scene");
    const bool sceneAtRest = proc.getParam ("sceneAmt") < 0.005f;
    for (int i = 0; i < ss::kNumScenes; ++i)
    {
        auto* b = sceneButtons[(size_t) i];
        const bool lit = scene == i + 1;
        // the selected effect flashes while the knob is at rest, as on the unit
        const bool flash = lit && sceneAtRest && (Time::getMillisecondCounter() / 400) % 2 == 0;
        if ((bool) b->getProperties()["lit"] != lit || (bool) b->getProperties()["flash"] != flash)
        { b->getProperties().set ("lit", lit); b->getProperties().set ("flash", flash); b->repaint(); }
    }
    const int iso = (int) proc.getParam ("isolate");
    for (int i = 0; i < 4; ++i)
        if ((bool) isoButtons[(size_t) i]->getProperties()["lit"] != (iso == i + 1)) { isoButtons[(size_t) i]->getProperties().set ("lit", iso == i + 1); isoButtons[(size_t) i]->repaint(); }
    const int xs = (int) proc.getParam ("xsound");
    for (int d = 0; d <= ss::kNumDrums; ++d)
    {
        auto* b = padButtons[(size_t) d];
        bool lit = xs == d;
        if (d < ss::kNumDrums)
        {
            const int h = st.hitFlash[(size_t) d].load();
            if (h != lastHits[(size_t) d]) { lastHits[(size_t) d] = h; flashFrames[(size_t) d] = 3; }
            if (flashFrames[(size_t) d] > 0) { --flashFrames[(size_t) d]; lit = true; }
        }
        const bool flash = ! (flashFrames[(size_t) (d % ss::kNumDrums)] > 0) && xs == d && ! st.xpadActive.load();
        if ((bool) b->getProperties()["lit"] != lit || (bool) b->getProperties()["flash"] != flash)
        { b->getProperties().set ("lit", lit); b->getProperties().set ("flash", flash); b->repaint(); }
    }
    const int rel = (int) proc.getParam ("release");
    for (int i = 0; i < 3; ++i)
        if ((bool) releaseButtons[(size_t) i]->getProperties()["lit"] != (rel == i)) { releaseButtons[(size_t) i]->getProperties().set ("lit", rel == i); releaseButtons[(size_t) i]->repaint(); }
    overdub->getProperties().set ("lit", st.overdubOn.load());
    del->getProperties().set ("lit", deleteArmed);
    del->getProperties().set ("flash", deleteArmed && (Time::getMillisecondCounter() / 250) % 2 == 0);
    const bool tapMode = proc.getParam ("bpmMode") > 0.5f;
    autoTap->setButtonText (tapMode ? "TAP MODE" : "AUTO");
    autoTap->getProperties().set ("lit", ! tapMode);
    connection->setButtonText (proc.getParam ("connection") > 0.5f ? "MASTER +4 dB" : "SEND/RETURN -10 dB");
    connection->getProperties().set ("lit", true);
    for (auto* b : { overdub, del, autoTap, connection }) b->repaint();

    // the knob labels follow the selected SCENE FX
    const auto names = ss::sceneControlNames ((ss::SceneType) scene);
    sceneKnob->label = names.knob;
    sub1->label = names.sub1;
    sub2->label = names.sub2;
    sceneKnob->slider.getProperties().set ("tint", (int64) (scene > 0 ? sceneColour (scene) : lnf.theme().accent).getARGB());
    if (scene > 0 && scene != (int) ss::SceneType::Noise && scene != (int) ss::SceneType::ReverbUp && scene != (int) ss::SceneType::ReverbDown)
        sub1->label = String ("ECHO TIME  ") + ss::echoTimeName (ss::echoTimeIndex (proc.getParam ("sub1")));
    strip.repaint();
    lever.repaint();
    repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2)); repaint (bpmDisplay.expanded (2)); repaint (odGrid.expanded (4));
    repaint (sceneSec); repaint (isoSec.withHeight (40)); repaint (sampleInfo);
}

// ---------------------------------------------------------------- layout
void SceneStationContent::resized()
{
    auto place = [] (Component& c, int x, int y, int w, int h) { c.setBounds (x, y, w, h); };
    header = { 0, 0, W, 52 };
    place (presetBox, 330, 13, 240, 26);
    place (themeBox, 820, 13, 150, 26);
    place (sizeBox, 980, 13, 80, 26);
    place (midiBox, 1070, 13, 114, 26);

    const int topY = 60, topH = 96;
    inSec = { 16, topY, 250, topH };
    bpmSec = { 276, topY, 470, topH };
    srcSec = { 756, topY, 168, topH };
    outSec = { 934, topY, 250, topH };
    place (input->slider, inSec.getX() + 18, topY + 22, 56, 56);
    inMeter = { inSec.getX() + 90, topY + 34, 150, 12 };
    place (*connection, inSec.getX() + 90, topY + 56, 150, 28);
    place (output->slider, outSec.getRight() - 74, topY + 22, 56, 56);
    outMeter = { outSec.getX() + 12, topY + 34, 150, 12 };

    bpmDisplay = { bpmSec.getX() + 14, topY + 28, 150, 58 };
    {
        int x = bpmSec.getX() + 176;
        const int y1 = topY + 28, y2 = topY + 60, bw = 90, bh = 26;
        place (*autoTap, x, y1, bw, bh);
        place (*tap, x, y2, bw, bh);
        place (*nudgeDown, x + 96, y1, bw, bh);
        place (*nudgeUp, x + 96, y2, bw, bh);
        place (*quantize, x + 192, y1, 86, bh);
        place (*host, x + 192, y2, 86, bh);
    }
    place (*srcInput, srcSec.getX() + 12, topY + 34, 70, 44);
    place (*srcXPad, srcSec.getX() + 88, topY + 34, 70, 44);

    const int mainY = topY + topH + 10;
    sceneSec = { 16, mainY, 500, 352 };
    releaseSec = { 16, sceneSec.getBottom() + 10, 500, H - 16 - (sceneSec.getBottom() + 10) };
    isoSec = { 526, mainY, 240, H - 16 - mainY };
    xpadSec = { 776, mainY, 408, H - 16 - mainY };

    // scene: build-up row, big knob with sub parameters, break-down row
    {
        const int bw = 88, bh = 36, gap = 6, x0 = sceneSec.getX() + 14;
        for (int i = 0; i < 5; ++i)
        {
            place (*sceneButtons[(size_t) i], x0 + i * (bw + gap), sceneSec.getY() + 50, bw, bh);
            place (*sceneButtons[(size_t) (i + 5)], x0 + i * (bw + gap), sceneSec.getBottom() - 50, bw, bh);
        }
        place (sceneKnob->slider, sceneSec.getCentreX() - 105, sceneSec.getY() + 98, 210, 196);
        place (sub1->slider, sceneSec.getX() + 34, sceneSec.getY() + 150, 78, 78);
        place (sub2->slider, sceneSec.getRight() - 112, sceneSec.getY() + 150, 78, 78);
    }
    // release
    {
        const int y = releaseSec.getY() + 36;
        for (int i = 0; i < 3; ++i) place (*releaseButtons[(size_t) i], releaseSec.getX() + 14, y + i * 32, 120, 28);
        place (lever, releaseSec.getX() + 150, y + 6, releaseSec.getWidth() - 164, 76);
    }
    // isolate
    {
        const int x0 = isoSec.getX() + 14, bw = (isoSec.getWidth() - 28 - 6) / 2;
        for (int i = 0; i < 4; ++i) place (*isoButtons[(size_t) i], x0 + (i % 2) * (bw + 6), isoSec.getY() + 38 + (i / 2) * 42, bw, 36);
        int y = isoSec.getY() + 132;
        for (auto* k : { hi, mid, low })
        {
            place (k->slider, isoSec.getCentreX() - 48, y, 96, 96);
            y += 128;
        }
    }
    // x-pad
    {
        const int x0 = xpadSec.getX() + 14, pw = (xpadSec.getWidth() - 28 - 4 * 6) / 5;
        for (int d = 0; d <= ss::kNumDrums; ++d) place (*padButtons[(size_t) d], x0 + d * (pw + 6), xpadSec.getY() + 40, pw, 64);
        const int y = xpadSec.getY() + 116;
        place (*bank, x0, y, 70, 28);
        sampleInfo = { x0 + 78, y, xpadSec.getWidth() - 106, 28 };
        place (pitch->slider, x0 + 4, y + 50, 84, 84);
        place (xLevel->slider, x0 + 100, y + 50, 84, 84);
        place (*hold, x0 + 206, y + 46, 174, 30);
        place (*overdub, x0 + 206, y + 82, 84, 30);
        place (*del, x0 + 296, y + 82, 84, 30);
        odGrid = { x0, y + 170, xpadSec.getWidth() - 28, 100 };
        place (strip, x0, xpadSec.getBottom() - 92, xpadSec.getWidth() - 28, 78);
    }
}

// ---------------------------------------------------------------- painting
void SceneStationContent::drawKnobLabel (Graphics& g, const Knob& k, const String& text)
{
    const auto& t = lnf.theme();
    auto b = k.slider.getBounds();
    g.setColour (t.dim.brighter (t.finish == Theme::Flat ? 0.0f : 0.25f));
    g.setFont (Font (FontOptions (11.0f, Font::bold)).withExtraKerningFactor (0.06f));
    g.drawFittedText (text, b.getX() - 30, b.getBottom() - 2, b.getWidth() + 60, 16, Justification::centred, 1);
}

void SceneStationContent::drawMeter (Graphics& g, Rectangle<float> r, float peak)
{
    const auto& t = lnf.theme();
    g.setColour (Colours::black.withAlpha (t.finish == Theme::Flat ? 0.12f : 0.5f));
    g.fillRoundedRectangle (r, 2.0f);
    const int n = 15;
    const float db = (float) ss::gainToDb (peak);
    const float segW = (r.getWidth() - 2) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float segDb = -42.0f + 45.0f * (float) i / (float) (n - 1);
        const bool lit = db >= segDb;
        const Colour c = i >= n - 2 ? Colour (0xffff3b30) : (i >= n - 5 ? Colour (0xffffc83a) : Colour (0xff3ae374));
        g.setColour (lit ? c : c.withAlpha (0.12f));
        g.fillRoundedRectangle (r.getX() + 1 + segW * (float) i + 1, r.getY() + 2, segW - 2, r.getHeight() - 4, 1.0f);
    }
}

void SceneStationContent::drawBpm (Graphics& g, Rectangle<float> r)
{
    const auto& t = lnf.theme();
    const auto& st = proc.getStatus();
    g.setColour (t.display);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (t.edge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    const bool failed = st.autoFailed.load();
    const bool blinkOff = failed && (Time::getMillisecondCounter() / 300) % 2 == 0;
    const Colour dc = t.displayText;
    // ghost segments then the value, like a 7-segment display
    g.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), 34.0f, Font::bold)));
    g.setColour (dc.withAlpha (0.08f));
    g.drawText ("888.8", r.reduced (8, 2).withTrimmedBottom (14), Justification::centredRight);
    if (! blinkOff)
    {
        g.setColour (dc);
        g.drawText (String (st.bpm.load(), 1), r.reduced (8, 2).withTrimmedBottom (14), Justification::centredRight);
    }
    static const char* src[3] = { "AUTO", "TAP", "HOST" };
    g.setFont (Font (FontOptions (10.0f, Font::bold)));
    g.setColour (dc.withAlpha (0.8f));
    g.drawText (String ("BPM  ") + src[jlimit (0, 2, st.bpmSource.load())] + (failed ? "  ?" : ""), r.reduced (8, 4).removeFromBottom (12), Justification::left);
    // beat LEDs
    const int beat = ((int) std::floor (st.beat.load()) % 4 + 4) % 4;
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (i == beat ? dc : dc.withAlpha (0.15f));
        g.fillEllipse (r.getRight() - 52 + (float) i * 11, r.getBottom() - 12, 6, 6);
    }
}

void SceneStationContent::drawOverdub (Graphics& g, Rectangle<float> r)
{
    const auto& t = lnf.theme();
    const auto& st = proc.getStatus();
    const bool on = st.overdubOn.load();
    const int step = st.overdubStep.load();
    const int mutes = st.muteMask.load();
    g.setColour (t.display.withAlpha (t.finish == Theme::Flat ? 1.0f : 0.85f));
    g.fillRoundedRectangle (r, 5.0f);
    const float lw = 54, cw = (r.getWidth() - lw - 10) / (float) ss::kOverdubSteps, ch = (r.getHeight() - 22) / (float) ss::kNumDrums;
    g.setFont (Font (FontOptions (10.0f, Font::bold)));
    g.setColour (t.displayText.withAlpha (0.8f));
    g.drawText (on ? "OVERDUB LOOP  (4 BEATS)" : "OVERDUB OFF", r.reduced (8, 3).removeFromTop (14), Justification::left);
    for (int d = 0; d < ss::kNumDrums; ++d)
    {
        const float y = r.getY() + 18 + ch * (float) d;
        const bool muted = (mutes >> d) & 1;
        g.setColour (t.displayText.withAlpha (muted ? 0.3f : 0.75f));
        g.drawText (String (ss::xsoundName ((ss::XSound) d)) + (muted ? " M" : ""), Rectangle<float> (r.getX() + 6, y, lw, ch), Justification::centredLeft);
        const int pat = st.pattern[(size_t) d].load();
        for (int s = 0; s < ss::kOverdubSteps; ++s)
        {
            auto cell = Rectangle<float> (r.getX() + lw + cw * (float) s, y + 1, cw - 2, ch - 2);
            const bool hit = (pat >> s) & 1;
            Colour c = hit ? sectionColour (2) : t.displayText.withAlpha (s % 4 == 0 ? 0.16f : 0.08f);
            if (hit && muted) c = c.withAlpha (0.35f);
            if (on && s == step) c = hit ? Colours::white : t.displayText.withAlpha (0.35f);
            g.setColour (c);
            g.fillRoundedRectangle (cell, 1.5f);
        }
    }
}

void SceneStationContent::paint (Graphics& g)
{
    const auto& t = lnf.theme();
    g.fillAll (t.bg);
    if (t.finish == Theme::Gloss)
    {
        ColourGradient sheen (Colours::white.withAlpha (0.05f), 0, 0, Colours::transparentWhite, 0, (float) H * 0.4f, false);
        g.setGradientFill (sheen);
        g.fillRect (0, 0, W, H / 2);
    }

    // header
    // header text sits on the background, not on a panel, so pick a colour that reads on it
    const bool darkBg = t.bg.getPerceivedBrightness() < 0.5f;
    const Colour headText = darkBg ? Colour (0xffeef1f5) : Colour (0xff15171a), headDim = headText.withAlpha (0.55f);
    g.setColour (headText);
    g.setFont (Font (FontOptions (22.0f, Font::bold)).withExtraKerningFactor (0.18f));
    g.drawText ("SCENE STATION", 18, 10, 280, 32, Justification::centredLeft);
    g.setColour (headDim);
    g.setFont (Font (FontOptions (11.0f)).withExtraKerningFactor (0.1f));
    g.drawText ("REMIX STATION EFFECTS", 18, 34, 280, 14, Justification::centredLeft);
    g.drawText ("SETTING", 266, 13, 60, 26, Justification::centredRight);
    g.drawText ("THEME", 760, 13, 54, 26, Justification::centredRight);

    lnf.drawSection (g, inSec.toFloat(), "INPUT", sectionColour (4));
    lnf.drawSection (g, bpmSec.toFloat(), "BPM", sectionColour (4));
    lnf.drawSection (g, srcSec.toFloat(), "FX SOURCE", sectionColour (0));
    lnf.drawSection (g, outSec.toFloat(), "OUTPUT", sectionColour (4));
    lnf.drawSection (g, sceneSec.toFloat(), "SCENE FX", sectionColour (0));
    lnf.drawSection (g, releaseSec.toFloat(), "RELEASE FX", sectionColour (3));
    lnf.drawSection (g, isoSec.toFloat(), "ISOLATE FX", sectionColour (1));
    lnf.drawSection (g, xpadSec.toFloat(), "X-PAD FX", sectionColour (2));

    const auto& st = proc.getStatus();
    drawMeter (g, inMeter.toFloat(), st.inPeak.load());
    drawMeter (g, outMeter.toFloat(), st.outPeak.load());
    drawBpm (g, bpmDisplay.toFloat());
    drawOverdub (g, odGrid.toFloat());

    // scene row captions
    g.setColour (t.dim);
    g.setFont (Font (FontOptions (10.0f, Font::bold)).withExtraKerningFactor (0.15f));
    g.drawText ("BUILD-UP", sceneSec.getRight() - 120, sceneSec.getY() + 8, 106, 16, Justification::centredRight);
    g.drawText ("BREAK-DOWN", sceneSec.getRight() - 120, sceneSec.getBottom() - 70, 106, 16, Justification::centredRight);
    {
        static const char* sides[5] = { "SELECT AN EFFECT", "KILL  <  0  >  BOOST", "CUT  <  0  >  ADD", "TRANS  <  0  >  ROLL", "GATE  <  0  >  DRIVE" };
        g.drawText (sides[jlimit (0, 4, (int) proc.getParam ("isolate"))], isoSec.getX(), isoSec.getY() + 118, isoSec.getWidth(), 14, Justification::centred);
    }

    for (auto& k : knobs) drawKnobLabel (g, *k, k->label);

    // sample names under BANK
    {
        String s;
        for (int d = 0; d < ss::kNumDrums; ++d)
        {
            const String n = proc.sampleName (d);
            if (n.isNotEmpty()) s << ss::xsoundName ((ss::XSound) d) << ": " << n << "   ";
        }
        g.setColour (t.dim);
        g.setFont (Font (FontOptions (11.0f)));
        g.drawFittedText (s.isEmpty() ? String ("Built-in kit. BANK loads your own sounds.") : s.trim(), sampleInfo, Justification::centredLeft, 1);
    }
    if (deleteArmed)
    {
        g.setColour (sectionColour (3));
        g.setFont (Font (FontOptions (11.0f, Font::bold)));
        g.drawText ("Press a pad to delete its sound", odGrid.getX(), odGrid.getY() - 16, odGrid.getWidth(), 14, Justification::centredRight);
    }
}

// ============================================================================ editor
SceneStationEditor::SceneStationEditor (SceneStationProcessor& p) : AudioProcessorEditor (&p), proc (p), content (p)
{
    addAndMakeVisible (content);
    content.onScaleChange = [this] (float s) {
        proc.uiScale = s;
        setSize (roundToInt (SceneStationContent::W * s), roundToInt (SceneStationContent::H * s));
    };
    setResizable (true, true);
    setResizeLimits (SceneStationContent::W / 2, SceneStationContent::H / 2, SceneStationContent::W * 2, SceneStationContent::H * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) SceneStationContent::W / SceneStationContent::H);
    setSize (roundToInt (SceneStationContent::W * proc.uiScale), roundToInt (SceneStationContent::H * proc.uiScale));
}

void SceneStationEditor::resized()
{
    const float s = (float) getWidth() / (float) SceneStationContent::W;
    content.setTransform (AffineTransform::scale (s));
    content.setBounds (0, 0, SceneStationContent::W, SceneStationContent::H);
    proc.uiScale = s;
}
