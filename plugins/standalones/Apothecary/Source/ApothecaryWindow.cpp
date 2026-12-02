#include "ApothecaryWindow.h"

ApothecaryWindow::ApothecaryWindow (ApothecaryAudioProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setResizable (true, true);
    content = std::make_unique<ApothecaryAudioProcessorEditor> (proc);
    const float sc = juce::jlimit (0.7f, 2.5f, proc.editorState.uiScale);
    content->setBounds (0, 0, dw, dh);
    addAndMakeVisible (*content);
    setResizeLimits ((int) (dw * 0.7f), (int) (dh * 0.7f), (int) (dw * 2.5f), (int) (dh * 2.5f));
    if (auto* cons = getConstrainer()) cons->setFixedAspectRatio ((double) dw / (double) dh);
    setSize (juce::roundToInt (dw * sc), juce::roundToInt (dh * sc));
    ready = true;
    resized();
}

void ApothecaryWindow::resized()
{
    if (content == nullptr) return;
    const float sc = (float) getWidth() / (float) dw;
    content->setTransform (juce::AffineTransform::scale (sc));
    if (ready) proc.editorState.uiScale = sc;
}
