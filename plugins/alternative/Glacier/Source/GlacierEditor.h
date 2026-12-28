#pragma once

#include "GlacierProcessor.h"
#include "GlacierRender.h"
#include "SkUI.h"
#include "SkRiteExport.h"

// The two sounds you bring: your ice (memory slot 0) and a sound to send in (slot 1).
struct GlacierSounds
{
    explicit GlacierSounds (GlacierProcessor& p) : proc (p) {}
    bool load (int slot, const juce::File& f, juce::String& error);
    void refresh();                                  // reads the memory again
    bool has (int slot) const { return ! audio[slot].empty(); }
    juce::String name (int slot) const;
    GlacierProcessor& proc;
    std::vector<float> audio[2];                     // at the engine's rate
    // what the export renders: replaced as a whole, never changed under the render thread
    struct Held { juce::CriticalSection lock; std::shared_ptr<const std::vector<float>> ice, sound; };
    std::shared_ptr<Held> held = std::make_shared<Held>();
    int version = 0;
};

//==============================================================================
// The slab: the whole sound the ice is cut from, the part in use lit, the tail melting, and the frozen moment. Drag across it to
// cut a new piece; drag the amber marker to choose the moment Freeze holds. Drop a file on the left for your ice, on the right
// for a sound to send in.
class GlacierMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget, public juce::TooltipClient
{
public:
    GlacierMap (GlacierProcessor& p, GlacierSounds& s);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { grab = gNone; }
    void mouseMove (const juce::MouseEvent& e) override { hover = e.position; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }
    juce::String getTooltip() override;
    bool isInterestedInFileDrag (const juce::StringArray& f) override;
    void fileDragEnter (const juce::StringArray&, int x, int) override { dropX = x; dropping = true; repaint(); }
    void fileDragMove (const juce::StringArray&, int x, int) override { dropX = x; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int x, int) override;

    void say (const juce::String& m) { msg = m; msgTicks = 180; repaint(); }
    bool take (int slot, const juce::File& f);
    void openFile (int slot);
    const glacier::Dsp::View& current() const { return view; }
    bool hasView() const { return haveView; }

private:
    void tick() override;
    juce::Rectangle<float> slab() const { return { 14.0f, 34.0f, (float) getWidth() - 28.0f, (float) getHeight() - 62.0f }; }
    juce::Rectangle<float> keyRect (int i) const;
    void rebuild();                                  // the picture of the source
    int kind() const { return juce::roundToInt (typed.getParam (glacier::pIce)); }
    void set (int param, float v);

    GlacierProcessor& typed;
    GlacierSounds& sounds;
    glacier::Dsp::View view {};
    bool haveView = false;
    std::vector<float> peaks; double sourceSeconds = 0; int shownKind = -1, shownVersion = -1;
    enum Grab { gNone, gCut, gMoment };
    Grab grab = gNone; float downAt = 0;
    juce::Point<float> hover;
    bool dropping = false; int dropX = 0;
    juce::String msg; int msgTicks = 0, lastCaptures = -1, lastMem = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
class GlacierEditor : public sk::ui::Editor
{
public:
    explicit GlacierEditor (GlacierProcessor& p);
    ~GlacierEditor() override = default;

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;

    class SoundBox; class ExportBox;
    GlacierProcessor& typed;
    GlacierSounds sounds;
    GlacierMap map;
    sk::rite::ExportSet<GlacierProcessor> renders;
    SoundBox* soundBox = nullptr; ExportBox* exportBox = nullptr;
    juce::Component* dMoment = nullptr; juce::Component* rDrift = nullptr;
    bool soundPage = false; juce::uint32 lastSeed = 0; int lastSounds = -1;
};
