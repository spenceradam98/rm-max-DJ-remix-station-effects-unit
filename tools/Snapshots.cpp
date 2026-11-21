// Renders the editor in every theme to PNG files (for the docs), plus a themes.png overview.
// Build with -DSCENESTATION_BUILD_SNAPSHOTS=ON; on Linux run under a display (e.g. xvfb-run).
// Usage: scenestation_snapshots <out-dir>
#include "../Source/plugin/PluginProcessor.h"
#include "../Source/plugin/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory());
    dir.createDirectory();
    SceneStationProcessor proc;
    proc.setCurrentProgram (6);   // Dub Breakdown: echo + cut/add + release echo
    proc.prepareToPlay (48000, 512);
    // put the panel in a playing state: knobs turned, overdub running, strip touched
    proc.setParam ("sceneAmt", 0.62f);
    proc.setParam ("isoLow", -0.55f);
    proc.setParam ("isoHi", 0.35f);
    proc.setParam ("xsound", 1);
    proc.setParam ("xTouch", 1);
    proc.setParam ("xPos", 0.3f);
    proc.postEvent (ss::EventType::Overdub);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    const double spb = 48000.0 * 60.0 / 124.0;
    for (int b = 0; b < 400; ++b)
    {
        if (b == 60) proc.postEvent (ss::EventType::Hit, 0);
        if (b == 110) proc.postEvent (ss::EventType::Hit, 2);
        if (b == 150) proc.postEvent (ss::EventType::Hit, 0);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
            {
                const double n = b * 512.0 + i, t = std::fmod (n, spb) / 48000.0;
                buf.setSample (c, i, (float) (0.6 * std::sin (2 * 3.14159 * (50 + 80 * std::exp (-t / 0.03)) * t) * std::exp (-t / 0.12)
                                              + 0.1 * std::sin (n * 0.0144)));
            }
        proc.processBlock (buf, midi);
    }

    auto write = [&] (const juce::Image& img, const juce::String& name)
    {
        juce::FileOutputStream out (dir.getChildFile (name));
        out.setPosition (0); out.truncate();
        juce::PNGImageFormat().writeImageToStream (img, out);
    };

    std::vector<juce::Image> shots;
    for (int t = 0; t < (int) allThemes().size(); ++t)
    {
        proc.themeName = allThemes()[(size_t) t].name;
        proc.uiScale = 1.0f;
        std::unique_ptr<SceneStationEditor> ed (dynamic_cast<SceneStationEditor*> (proc.createEditor()));
        ed->setSize (SceneStationContent::W, SceneStationContent::H);
        ed->getContent().refresh();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        write (img, juce::String (t) + "_" + proc.themeName.removeCharacters (" ") + ".png");
        shots.push_back (img);
    }

    // overview: two columns at half size
    const int w = SceneStationContent::W / 2, h = SceneStationContent::H / 2, gap = 8;
    const int rows = ((int) shots.size() + 1) / 2;
    juce::Image all (juce::Image::RGB, 2 * w + 3 * gap, rows * h + (rows + 1) * gap, true);
    juce::Graphics g (all);
    g.fillAll (juce::Colour (0xff101010));
    for (size_t i = 0; i < shots.size(); ++i)
        g.drawImage (shots[i], juce::Rectangle<float> ((float) (gap + (int) (i % 2) * (w + gap)), (float) (gap + (int) (i / 2) * (h + gap)), (float) w, (float) h));
    write (all, "themes.png");
    return 0;
}
