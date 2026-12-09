#include "RioEq9BandInteractive.h"
#include "../DSP/RioExactZeroInitHelper.h"
#include <cmath>

namespace rioaudio::ui
{
RioEq9BandInteractive::RioEq9BandInteractive()
{
    resetAllBandsToZero();
}

void RioEq9BandInteractive::resetAllBandsToZero()
{
    for (int i = 0; i < numBands; ++i)
        bandGainsDb[(size_t) i] = 0.0f;
    repaint();
}

void RioEq9BandInteractive::setBandGainDb(int bandIndex, float gainDb)
{
    if (bandIndex < 0 || bandIndex >= numBands)
        return;
    bandGainsDb[(size_t) bandIndex] = rioaudio::dsp::roundToOneDecimalClean(juce::jlimit(-18.0f, 18.0f, gainDb));
    repaint();
}

float RioEq9BandInteractive::getBandGainDb(int bandIndex) const noexcept
{
    if (bandIndex < 0 || bandIndex >= numBands)
        return 0.0f;
    return bandGainsDb[(size_t) bandIndex];
}

double RioEq9BandInteractive::getBandFrequencyHz(int bandIndex) const noexcept
{
    if (bandIndex < 0 || bandIndex >= numBands)
        return 1000.0;
    return bandFreqsHz[(size_t) bandIndex];
}

juce::Rectangle<float> RioEq9BandInteractive::getPlotBounds() const noexcept
{
    return getLocalBounds().toFloat().reduced(38.0f, 14.0f);
}

float RioEq9BandInteractive::freqToX(double freqHz, const juce::Rectangle<float>& plot) const noexcept
{
    const double minF = 30.0;
    const double maxF = 20000.0;
    const double norm = (std::log10(juce::jlimit(minF, maxF, freqHz)) - std::log10(minF))
                        / (std::log10(maxF) - std::log10(minF));
    return plot.getX() + (float) norm * plot.getWidth();
}

double RioEq9BandInteractive::xToFreq(float x, const juce::Rectangle<float>& plot) const noexcept
{
    const double minF = 30.0;
    const double maxF = 20000.0;
    const double norm = juce::jlimit(0.0, 1.0, (double) ((x - plot.getX()) / plot.getWidth()));
    return minF * std::pow(maxF / minF, norm);
}

float RioEq9BandInteractive::gainToY(float gainDb, const juce::Rectangle<float>& plot) const noexcept
{
    const float clamped = juce::jlimit(-12.0f, 12.0f, gainDb);
    const float norm = (12.0f - clamped) / 24.0f;
    return plot.getY() + norm * plot.getHeight();
}

float RioEq9BandInteractive::yToGain(float y, const juce::Rectangle<float>& plot) const noexcept
{
    const float norm = juce::jlimit(0.0f, 1.0f, (y - plot.getY()) / plot.getHeight());
    const float raw = 12.0f - norm * 24.0f;
    return rioaudio::dsp::roundToOneDecimalClean(raw);
}

int RioEq9BandInteractive::findNearestNode(juce::Point<float> pt, const juce::Rectangle<float>& plot) const noexcept
{
    int bestIdx = -1;
    float bestDistSq = 18.0f * 18.0f;
    for (int i = 0; i < numBands; ++i)
    {
        const float nx = freqToX(bandFreqsHz[(size_t) i], plot);
        const float ny = gainToY(bandGainsDb[(size_t) i], plot);
        const float dx = pt.x - nx;
        const float dy = pt.y - ny;
        const float d2 = dx * dx + dy * dy;
        if (d2 <= bestDistSq)
        {
            bestDistSq = d2;
            bestIdx = i;
        }
    }
    return bestIdx;
}

void RioEq9BandInteractive::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff0d131f));
    g.fillRoundedRectangle(bounds, 10.0f);
    g.setColour(juce::Colour(0x24ffffff));
    g.drawRoundedRectangle(bounds, 10.0f, 1.0f);

    const auto plot = getPlotBounds();

    const std::array<float, 5> dbLines { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f };
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    for (float db : dbLines)
    {
        const float y = gainToY(db, plot);
        g.setColour(std::abs(db) < 0.01f ? juce::Colour(0x55ffffff) : juce::Colour(0x16ffffff));
        g.drawHorizontalLine((int) std::round(y), plot.getX(), plot.getRight());

        g.setColour(juce::Colour(0xaa9aa6bd));
        juce::String label = (db > 0.0f ? "+" : "") + juce::String((int) db) + " dB";
        g.drawText(label, 2, (int) std::round(y) - 8, 34, 16, juce::Justification::right);
    }

    const std::array<double, 7> gridFreqs { 50.0, 100.0, 250.0, 500.0, 1000.0, 5000.0, 10000.0 };
    for (double f : gridFreqs)
    {
        const float x = freqToX(f, plot);
        g.setColour(juce::Colour(0x16ffffff));
        g.drawVerticalLine((int) std::round(x), plot.getY(), plot.getBottom());

        g.setColour(juce::Colour(0xaa9aa6bd));
        juce::String fText = (f >= 1000.0) ? (juce::String((int) (f / 1000.0)) + "k") : juce::String((int) f);
        g.drawFittedText(fText, (int) std::round(x) - 16, (int) plot.getBottom() + 1, 32, 13,
                         juce::Justification::centred, 1);
    }

    juce::Path curve;
    const int steps = juce::jmax(60, (int) plot.getWidth());
    for (int s = 0; s <= steps; ++s)
    {
        const float t = (float) s / (float) steps;
        const float x = plot.getX() + t * plot.getWidth();
        const double freq = xToFreq(x, plot);

        float sumDb = 0.0f;
        for (int i = 0; i < numBands; ++i)
        {
            const double octDist = std::log2(freq / juce::jmax(20.0, bandFreqsHz[(size_t) i]));
            const double bell = std::exp(-0.5 * std::pow(octDist / 0.45, 2.0));
            sumDb += bandGainsDb[(size_t) i] * (float) bell;
        }
        const float y = gainToY(sumDb, plot);
        if (s == 0)
            curve.startNewSubPath(x, y);
        else
            curve.lineTo(x, y);
    }

    g.setColour(juce::Colour(0xff9b6bff));
    g.strokePath(curve, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    for (int i = 0; i < numBands; ++i)
    {
        const float nx = freqToX(bandFreqsHz[(size_t) i], plot);
        const float ny = gainToY(bandGainsDb[(size_t) i], plot);
        const bool isSel = (i == activeBandIndex);

        g.setColour(isSel ? juce::Colour(0xffffffff) : juce::Colour(0xff9b6bff));
        g.fillEllipse(nx - 5.5f, ny - 5.5f, 11.0f, 11.0f);
        g.setColour(juce::Colour(0xff0d131f));
        g.drawEllipse(nx - 5.5f, ny - 5.5f, 11.0f, 11.0f, 1.5f);
    }
}

void RioEq9BandInteractive::mouseDown(const juce::MouseEvent& e)
{
    const auto plot = getPlotBounds();
    activeBandIndex = findNearestNode(e.position, plot);
    if (activeBandIndex >= 0)
        mouseDrag(e);
}

void RioEq9BandInteractive::mouseDrag(const juce::MouseEvent& e)
{
    if (activeBandIndex < 0 || activeBandIndex >= numBands)
        return;

    const auto plot = getPlotBounds();
    const float newGain = yToGain(e.position.y, plot);
    bandGainsDb[(size_t) activeBandIndex] = newGain;

    if (allowFreqDrag && !e.mods.isShiftDown())
    {
        const double newFreq = std::round(xToFreq(e.position.x, plot));
        bandFreqsHz[(size_t) activeBandIndex] = newFreq;
        if (onBandFreqChanged)
            onBandFreqChanged(activeBandIndex, newFreq);
    }

    if (onBandGainChanged)
        onBandGainChanged(activeBandIndex, newGain);

    if (onStatusMessage)
    {
        const double f = bandFreqsHz[(size_t) activeBandIndex];
        const juce::String fStr = (f >= 1000.0) ? (juce::String(f / 1000.0, 2) + " kHz") : (juce::String((int) f) + " Hz");
        const juce::String gStr = (newGain > 0.0f ? "+" : "") + juce::String(newGain, 1) + " dB";
        onStatusMessage("EQ Banda " + juce::String(activeBandIndex + 1) + " (" + fStr + "): " + gStr);
    }

    repaint();
}

void RioEq9BandInteractive::mouseUp(const juce::MouseEvent& e)
{
    juce::ignoreUnused(e);
    activeBandIndex = -1;
    repaint();
}

void RioEq9BandInteractive::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto plot = getPlotBounds();
    const int idx = findNearestNode(e.position, plot);
    if (idx >= 0 && idx < numBands)
    {
        bandGainsDb[(size_t) idx] = 0.0f;
        if (onBandGainChanged)
            onBandGainChanged(idx, 0.0f);
        repaint();
    }
}
} // namespace rioaudio::ui
