#pragma once

#include "PanelEditor.h"
#include "PluginProcessor.h"

class LeelooEditor : public PanelEditor
{
public:
    explicit LeelooEditor (LeelooProcessor&);

private:
    void paintGlows (juce::Graphics&) override;
    LeelooProcessor& proc;
};
