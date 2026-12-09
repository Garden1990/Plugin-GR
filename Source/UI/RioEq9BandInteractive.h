#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

namespace rioaudio::ui
{
class RioEq9BandInteractive : public juce::Component
{
public:
    static constexpr int numBands = 9;

    RioEq9BandInteractive();

    void resetAllBandsToZero();
    void setBandGainDb(int bandIndex, float gainDb);
    float getBandGainDb(int bandIndex) const noexcept;
    double getBandFrequencyHz(int bandIndex) const noexcept;

    std::function<void(int bandIndex, float newGainDb)> onBandGainChanged;
    std::function<void(int bandIndex, double newFreqHz)> onBandFreqChanged;
    std::function<void(const juce::String&)> onStatusMessage;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

private:
    std::array<double, numBands> bandFreqsHz { 75.0, 150.0, 250.0, 400.0, 800.0, 1500.0, 4500.0, 8000.0, 12000.0 };
    std::array<float, numBands> bandGainsDb  { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

    int activeBandIndex = -1;
    bool allowFreqDrag = true;

    juce::Rectangle<float> getPlotBounds() const noexcept;
    float freqToX(double freqHz, const juce::Rectangle<float>& plot) const noexcept;
    double xToFreq(float x, const juce::Rectangle<float>& plot) const noexcept;
    float gainToY(float gainDb, const juce::Rectangle<float>& plot) const noexcept;
    float yToGain(float y, const juce::Rectangle<float>& plot) const noexcept;
    int findNearestNode(juce::Point<float> pt, const juce::Rectangle<float>& plot) const noexcept;
};
} // namespace rioaudio::ui
