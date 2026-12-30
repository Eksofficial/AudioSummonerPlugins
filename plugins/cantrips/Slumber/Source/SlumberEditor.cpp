#include "SlumberEditor.h"

using namespace slm;

juce::AudioProcessorEditor* SlumberTraits::createEditor (sk::SkProcessorBase& p)
{
    auto& P = sk::cantrip::pal();
    P.panel = juce::Colour (0xff120c1c); P.edge = juce::Colour (0xff4a3b6c); P.gold = juce::Colour (0xffd8b25a);
    P.ink = juce::Colour (0xfff1e9dc); P.dim = juce::Colour (0xffa094ba); P.well = juce::Colour (0xff0a0712);
    P.btn = juce::Colour (0xffa52a24); P.btnInk = juce::Colour (0xfffff0e2);
    return sk::cantrip::makeEditor<SlumberEditor> (static_cast<SlumberProcessor&> (p));
}

//==============================================================================
void SlumberScene::update (float dt)
{
    const bool live = typed.copyView (view);
    const int acc = live ? view.accident : -1;
    st.time = (float) time;
    st.level += (view.outLevel - st.level) * juce::jmin (1.0f, dt * 6.0f);
    if (acc >= 0) st.accident = acc;
    st.open += ((acc >= 0 ? 1.0f : 0.0f) - st.open) * juce::jmin (1.0f, dt * 9.0f);
    if (acc < 0 && st.open < 0.15f) st.accident = -1;
    st.breath += dt * (st.accident >= 0 ? 2.6f : 1.25f);          // (it breathes faster while something happens, without a jump)
    st.stir = juce::jmax (0.0f, st.stir - dt * 1.6f);
    st.kept = juce::jmax (0.0f, st.kept - dt);
    st.dream = (int) std::lround (param (pDream)); st.held = param (pFreeze) > 0.5f; st.old = param (pClassic) > 0.5f;

    const int idx = typed.getPresetIndex();
    const auto name = juce::isPositiveAndBelow (idx, typed.numPresets()) ? art::baseName (typed.presetName (idx)) : juce::String (st.old ? "Old project" : "Your own");
    if (name != st.presetName)
    {
        st.presetName = name; st.preset = -1;
        for (int i = 0; i < typed.numFactoryPresets(); ++i) if (typed.presetName (i) == name) st.preset = i;
    }
}

void SlumberScene::sceneDown (juce::Point<float>, const juce::MouseEvent&)
{
    typed.setParamFromUi (pFreeze, param (pFreeze) > 0.5f ? 0.0f : 1.0f);
}

//==============================================================================
SlumberEditor::SlumberEditor (SlumberProcessor& p)
    : Editor (p, { "Slumber", sk::ui::Emblem::eye,
                   "Play something in, and the beast dreams it back: a long bed made of your own sound. The presets do the work. "
                   "ROLL OVER gives you another dream of the same preset. Every dream has a number, and the same number is always the same dream; "
                   "GO BACK returns to the one before, KEEP saves it with your presets. "
                   "RESTLESS is how often something happens by itself: your last seconds come back backwards, slower, faster or stuck, the tape slips, "
                   "or it hums along. It happens at the same place in your song every time, so the bounce has it too. "
                   "Set KEY to the key of your song. Click the beast to hold the sound; click again to let it go. The hum follows how loud you play." }),
      typed (p), scene (p)
{
    setScene (scene);
    bar (pMix); bar (pRestless); bar (pKey);
    over = &button ("Roll Over", [this] { roll(); });
    over->setTooltip ("Another dream of this preset. (In a project made before 1.0 it keeps the old sound: pick a preset first.)");
    pair.back.onClick = [this] { goBack(); };
    pair.keep.onClick = [this] { keep(); };
    pair.back.setTooltip ("Back to the dream before this one.");
    pair.keep.setTooltip ("Saves this dream with your presets.");
    placeUnder (pair);
    setting (pOutput);
    outputSettings();
    tick();
}

juce::String SlumberEditor::presetNow() const
{
    const int i = typed.getPresetIndex();
    return juce::isPositiveAndBelow (i, typed.numPresets()) ? art::baseName (typed.presetName (i)) : juce::String();
}

// "preset|12,0,417": the dreams behind you, oldest first; another preset forgets them
juce::StringArray SlumberEditor::been() const
{
    const auto s = typed.state->state.getProperty ("dreams", "").toString();
    if (s.upToFirstOccurrenceOf ("|", false, false) != presetNow()) return {};
    return juce::StringArray::fromTokens (s.fromFirstOccurrenceOf ("|", false, false), ",", "");
}
void SlumberEditor::setBeen (const juce::StringArray& a)
{
    typed.state->state.setProperty ("dreams", presetNow() + "|" + a.joinIntoString (","), nullptr);
}

void SlumberEditor::roll()
{
    auto b = been(); b.removeEmptyStrings();
    const int was = dream(); int next = was;
    while (next == was) next = 1 + juce::Random::getSystemRandom().nextInt (999);
    b.add (juce::String (was));
    while (b.size() > 40) b.remove (0);
    setBeen (b);
    typed.setParamFromUi (pDream, (float) next);
    scene.rolled();
    tick();
}

void SlumberEditor::goBack()
{
    auto b = been(); b.removeEmptyStrings();
    const int to = b.isEmpty() ? 0 : b[b.size() - 1].getIntValue();
    if (! b.isEmpty()) { b.remove (b.size() - 1); setBeen (b); }
    typed.setParamFromUi (pDream, (float) juce::jlimit (0, 999, to));
    scene.rolled();
    tick();
}

void SlumberEditor::keep()
{
    const auto name = presetNow();
    if (typed.saveUserPreset ((name.isEmpty() ? juce::String ("My sleeper") : name) + ", dream " + juce::String (dream()))) scene.kept();
}

void SlumberEditor::tick()
{
    const bool old = typed.getParam (pClassic) > 0.5f, back = ! old && (dream() > 0 || ! been().isEmpty());
    if (over != nullptr && over->isEnabled() == old) { over->setEnabled (! old); over->setAlpha (old ? 0.4f : 1.0f); }
    if (pair.back.isEnabled() != back) { pair.back.setEnabled (back); pair.back.setAlpha (back ? 1.0f : 0.4f); }
    if (pair.keep.isEnabled() == old) { pair.keep.setEnabled (! old); pair.keep.setAlpha (old ? 0.4f : 1.0f); }
}
