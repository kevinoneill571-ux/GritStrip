#include "PluginEditor.h"

using namespace juce;

#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "dev"
#endif

namespace ui
{
static Font font (float size, bool bold = false)
{
    return Font (FontOptions (size, bold ? Font::bold : Font::plain));
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (Slider::textBoxTextColourId, col::muted);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, col::accent.withAlpha (0.3f));
    setColour (Label::textColourId, col::muted);
    setColour (TextEditor::backgroundColourId, col::surface);
    setColour (TextEditor::textColourId, col::text);
    setColour (TextEditor::outlineColourId, col::divider);
    setColour (TextEditor::focusedOutlineColourId, col::accent);
    setColour (PopupMenu::backgroundColourId, col::surface);
    setColour (PopupMenu::textColourId, col::text);
    setColour (PopupMenu::headerTextColourId, col::muted);
    setColour (PopupMenu::highlightedBackgroundColourId, col::accent.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (AlertWindow::backgroundColourId, col::surface);
    setColour (AlertWindow::textColourId, col::text);
    setColour (AlertWindow::outlineColourId, col::divider);
    setColour (TextButton::buttonColourId, col::surface);
    setColour (TextButton::textColourOffId, col::muted);
    setColour (TextButton::textColourOnId, Colours::white);
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, Slider& s)
{
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float r = jmin (area.getWidth(), area.getHeight()) * 0.5f - 2.0f;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const Colour accent = s.findColour (Slider::rotarySliderFillColourId).withMultipliedAlpha (s.isEnabled() ? 1.0f : 0.3f);

    Path trackArc;
    trackArc.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
    g.setColour (col::track);
    g.strokePath (trackArc, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

    const float from = bipolar ? (start + end) * 0.5f : start;
    if (std::abs (angle - from) > 0.01f)
    {
        Path valueArc;
        valueArc.addCentredArc (c.x, c.y, r, r, 0.0f, jmin (from, angle), jmax (from, angle), true);
        g.setColour (accent);
        g.strokePath (valueArc, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float faceR = r - 6.0f;
    g.setColour (col::knobFace);
    g.fillEllipse (Rectangle<float> (faceR * 2, faceR * 2).withCentre (c));
    g.setColour (s.isMouseOverOrDragging() ? col::text : col::white.withMultipliedAlpha (s.isEnabled() ? 0.85f : 0.3f));
    g.drawLine ({ c.getPointOnCircumference (faceR * 0.25f, angle), c.getPointOnCircumference (faceR - 2.0f, angle) }, 2.0f);
}

void LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos, float, float,
                                    Slider::SliderStyle, Slider& s)
{
    // Console fader: scale on the left, cap on the right
    const float trackX = (float) x + (float) w * 0.68f;
    auto yFor = [&] (double v) { return (float) y + (float) h * (1.0f - (float) s.valueToProportionOfLength (v)); };

    g.setColour (col::track);
    g.fillRoundedRectangle (trackX - 2.0f, (float) y, 4.0f, (float) h, 2.0f);
    g.setColour (col::accent.withAlpha (0.3f));
    g.fillRoundedRectangle (trackX - 2.0f, sliderPos, 4.0f, (float) (y + h) - sliderPos, 2.0f);

    g.setFont (font (9.5f));
    for (float db : { 12.0f, 10.0f, 5.0f, 0.0f, -5.0f, -10.0f, -20.0f, -30.0f, -40.0f, -60.0f, -90.0f })
    {
        const float yy = yFor (db);
        g.setColour (approximatelyEqual (db, 0.0f) ? col::text : col::faint);
        g.drawHorizontalLine (roundToInt (yy), trackX - 12.0f, trackX - 6.0f);
        const String t = db <= -89.0f ? String (CharPointer_UTF8 ("\xe2\x88\x9e")) : (db > 0 ? "+" : "") + String ((int) db);
        g.setColour (approximatelyEqual (db, 0.0f) ? col::text : col::muted);
        g.drawText (t, Rectangle<float> ((float) x, yy - 6.0f, trackX - 14.0f - (float) x, 12.0f), Justification::centredRight);
    }

    const auto cap = Rectangle<float> (30.0f, 16.0f).withCentre ({ trackX, sliderPos });
    g.setColour (Colour (0xff3a3f46));
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (s.isMouseOverOrDragging() ? col::accent : col::text);
    g.drawHorizontalLine (roundToInt (sliderPos), cap.getX() + 4.0f, cap.getRight() - 4.0f);
}

void LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float radius = r.getHeight() * 0.5f;
    const bool on = b.getToggleState();
    const Colour c = b.findColour (TextButton::buttonOnColourId);

    if (on)
    {
        g.setColour (c.withAlpha (0.18f));
        g.fillRoundedRectangle (r, radius);
        g.setColour (c.withAlpha (0.9f));
        g.drawRoundedRectangle (r, radius, 1.0f);
    }
    else
    {
        g.setColour (down ? col::track : (over ? Colour (0xff20242a) : Colours::transparentBlack));
        g.fillRoundedRectangle (r, radius);
        g.setColour (over ? col::faint.brighter (0.3f) : col::divider.brighter (0.15f));
        g.drawRoundedRectangle (r, radius, 1.0f);
    }
}

void LookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool over, bool)
{
    const bool on = b.getToggleState();
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (! b.isEnabled() ? col::faint
                 : on ? Colours::white
                      : (over ? col::text : col::muted));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), Justification::centred);
}

Font LookAndFeel::getTextButtonFont (TextButton&, int) { return font (10.5f, true); }
Font LookAndFeel::getLabelFont (Label& l) { return l.getFont(); }
void LookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (col::surface);
    g.setColour (col::divider);
    g.drawRect (0, 0, w, h);
}

Label* LookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (10.5f));
    l->setJustificationType (Justification::centred);
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    l->setColour (Label::outlineWhenEditingColourId, col::accent);
    l->setColour (Label::backgroundWhenEditingColourId, col::bg);
    l->setColour (Label::textWhenEditingColourId, col::text);
    return l;
}

//==============================================================================
Segmented::Segmented (RangedAudioParameter& p, StringArray l, Colour a)
    : labels (std::move (l)), accent (a),
      attachment (p, [this] (float v) { selected = roundToInt (v); repaint(); })
{
    attachment.sendInitialUpdate();
}

void Segmented::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float radius = r.getHeight() * 0.5f;
    g.setColour (col::divider.brighter (0.15f));
    g.drawRoundedRectangle (r, radius, 1.0f);

    const float segW = r.getWidth() / (float) labels.size();
    for (int i = 0; i < labels.size(); ++i)
    {
        auto seg = Rectangle<float> (r.getX() + segW * (float) i, r.getY(), segW, r.getHeight());
        if (i == selected)
        {
            g.setColour (accent.withAlpha (0.22f));
            g.fillRoundedRectangle (seg.reduced (2.0f), (r.getHeight() - 4.0f) * 0.5f);
        }
        g.setColour (i == selected ? Colours::white : col::muted);
        g.setFont (font (10.5f, true));
        g.drawText (labels[i], seg, Justification::centred);
    }
}

void Segmented::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, labels.size() - 1, (int) ((float) e.x / ((float) getWidth() / (float) labels.size())));
    attachment.setValueAsCompleteGesture ((float) i);
}

//==============================================================================
void LedMeter::paint (Graphics& g)
{
    const float ledH = ((float) getHeight() - 4.0f * 3.0f) / 5.0f;
    for (int i = 0; i < 5; ++i)
    {
        auto led = Rectangle<float> (0.0f, (float) i * (ledH + 3.0f), (float) getWidth(), ledH);
        const bool lit = value <= steps[(size_t) i];
        g.setColour (lit ? cols[(size_t) i] : col::track);
        g.fillRoundedRectangle (led, 2.0f);
    }
}

//==============================================================================
float IoMeter::dbToY (float db, float top, float height)
{
    const float lo = -60.0f, hi = 6.0f;
    return top + height * (1.0f - jlimit (0.0f, 1.0f, (db - lo) / (hi - lo)));
}

void IoMeter::update (MeterData& m)
{
    auto ballistic = [] (float& shown, float db) { shown = db > shown ? db : jmax (db, shown - 1.2f); };
    const float l = grit::gainToDb (m.peakL.exchange (0.0f));
    const float r = grit::gainToDb (m.peakR.exchange (0.0f));
    const float s = grit::gainToDb (m.rms.exchange (0.0f));
    ballistic (pl, l); ballistic (pr, r);
    rms = s > rms ? rms + (s - rms) * 0.5f : jmax (s, rms - 0.6f);
    if (l > holdL || r > holdR || --holdTimer <= 0)
    {
        holdL = jmax (l, holdTimer <= 0 ? -100.0f : holdL);
        holdR = jmax (r, holdTimer <= 0 ? -100.0f : holdR);
        holdTimer = 45;
    }
    repaint();
}

void IoMeter::paint (Graphics& g)
{
    const float h = (float) getHeight();
    const float barW = ((float) getWidth() - 4.0f) / 3.0f;

    auto bar = [&] (float x, float db, bool isRms)
    {
        auto full = Rectangle<float> (x, 0.0f, barW, h);
        g.setColour (col::track);
        g.fillRect (full);
        const float yy = dbToY (db, 0.0f, h);
        auto fill = full.withTop (yy);
        if (isRms)
            g.setColour (col::white.withAlpha (0.55f));
        else
        {
            ColourGradient grad (col::green, 0.0f, h, col::red, 0.0f, 0.0f, false);
            grad.addColour (1.0 - (dbToY (-12.0f, 0, h) / h), col::green);
            grad.addColour (1.0 - (dbToY (-3.0f, 0, h) / h), col::yellow);
            g.setGradientFill (grad);
        }
        g.fillRect (fill);
    };
    bar (0.0f, pl, false);
    bar (barW + 2.0f, pr, false);
    bar (2.0f * (barW + 2.0f), rms, true);

    g.setColour (col::text.withAlpha (0.8f));
    g.fillRect (0.0f, dbToY (holdL, 0, h), barW, 1.5f);
    g.fillRect (barW + 2.0f, dbToY (holdR, 0, h), barW, 1.5f);
    if (holdL > -0.05f || holdR > -0.05f)
    {
        g.setColour (col::red);
        g.fillRect (0.0f, 0.0f, barW * 2.0f + 2.0f, 3.0f);
    }
}

void AttenuationBar::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::track);
    g.fillRoundedRectangle (r, 2.0f);
    const float frac = jlimit (0.0f, 1.0f, -value / 40.0f);
    g.setColour (col::green);
    g.fillRoundedRectangle (r.withWidth (r.getWidth() * frac), 2.0f);
}

//==============================================================================
EqDisplay::EqDisplay (GritStripProcessor& p) : proc (p)
{
    using namespace ParamID;
    handles = {
        { lfFreq,  lfGain,  nullptr, col::brown, "LF" },
        { lmfFreq, lmfGain, lmfQ,    col::blue,  "LMF" },
        { hmfFreq, hmfGain, hmfQ,    col::green, "HMF" },
        { hfFreq,  hfGain,  nullptr, col::red,   "HF" },
        { hpf,     nullptr, nullptr, col::white, "HPF" },
        { lpf,     nullptr, nullptr, col::white, "LPF" },
    };
    setRepaintsOnMouseActivity (false);

    dbRange = jlimit (minRange, maxRange, proc.eqDisplayRange);
    zoomBtn.setButtonText (String (CharPointer_UTF8 ("\xc2\xb1")) + String (roundToInt (dbRange)) + " dB");
    zoomBtn.onClick = [this]
    {
        PopupMenu m;
        m.addSectionHeader ("VERTICAL SCALE");
        for (int r : { 3, 6, 12, 18, 24, 30 })
            m.addItem (r, String (CharPointer_UTF8 ("\xc2\xb1")) + String (r) + " dB", true, roundToInt (dbRange) == r);
        m.addSeparator();
        m.addItem (100, "Fit to curve");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&zoomBtn),
            [safe = Component::SafePointer<EqDisplay> (this)] (int result)
            {
                if (safe == nullptr || result == 0) return;
                if (result != 100) { safe->setRange ((float) result); return; }
                float peak = 0.0f;
                for (auto v : safe->curves.total) peak = jmax (peak, std::abs (v));
                for (auto* id : { ParamID::lfGain, ParamID::lmfGain, ParamID::hmfGain, ParamID::hfGain })
                    peak = jmax (peak, std::abs (safe->value (id)));
                safe->setRange (std::ceil ((jmin (peak, 27.0f) + 2.0f) / 3.0f) * 3.0f);
            });
    };
    addAndMakeVisible (zoomBtn);
    startTimerHz (30);
}

void EqDisplay::setRange (float r)
{
    dbRange = jlimit (minRange, maxRange, r);
    proc.eqDisplayRange = dbRange;
    zoomBtn.setButtonText (String (CharPointer_UTF8 ("\xc2\xb1")) + String (roundToInt (dbRange)) + " dB");
    repaint();
}

void EqDisplay::resized()
{
    zoomBtn.setBounds (getWidth() - 62, 5, 56, 17);
    lastSignature.clear();
    timerCallback();
}

float EqDisplay::value (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

void EqDisplay::setValue (const char* id, float v)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

Rectangle<float> EqDisplay::plotArea() const { return getLocalBounds().toFloat().reduced (1.0f).withTrimmedBottom (14.0f); }

float EqDisplay::xFor (double f) const
{
    const auto a = plotArea();
    return a.getX() + a.getWidth() * (float) (std::log (f / fMin) / std::log (fMax / fMin));
}

double EqDisplay::freqFor (float x) const
{
    const auto a = plotArea();
    return fMin * std::pow (fMax / fMin, (double) ((x - a.getX()) / a.getWidth()));
}

float EqDisplay::yFor (float db) const
{
    const auto a = plotArea();
    return a.getCentreY() - (db / dbRange) * (a.getHeight() * 0.5f - 4.0f);
}

float EqDisplay::dbFor (float y) const
{
    const auto a = plotArea();
    return (a.getCentreY() - y) / (a.getHeight() * 0.5f - 4.0f) * dbRange;
}

void EqDisplay::timerCallback()
{
    // Recompute only when something that shapes the curve has changed
    using namespace ParamID;
    std::vector<float> sig;
    for (auto* id : { hpf, lpf, eqOn, eqE, lfGain, lfFreq, lfBell, lmfGain, lmfFreq, lmfQ, hmfGain, hmfFreq, hmfQ,
                      hfGain, hfFreq, hfBell, filtersToSC, eqToSC, hq })
        sig.push_back (value (id));
    sig.push_back ((float) proc.getSampleRate());
    if (sig != lastSignature)
    {
        lastSignature = std::move (sig);
        recompute();
        repaint();
    }
}

void EqDisplay::recompute()
{
    const int n = jmax (2, (int) plotArea().getWidth());
    freqs.resize ((size_t) n);
    for (int i = 0; i < n; ++i)
        freqs[(size_t) i] = fMin * std::pow (fMax / fMin, (double) i / (double) (n - 1));
    curves = proc.computeEqCurves (freqs);
}

bool EqDisplay::handleActive (int i) const
{
    if (i == 4) return curves.hpOn;
    if (i == 5) return curves.lpOn;
    return curves.eqOn && curves.eqInPath;
}

Point<float> EqDisplay::handlePos (int i) const
{
    const auto& h = handles[(size_t) i];
    const float x = xFor (jlimit (fMin, fMax, (double) value (h.freqId)));
    if (h.gainId != nullptr)
        return { x, yFor (jlimit (-dbRange, dbRange, value (h.gainId))) };

    // filters: sit on the filter curve at the corner frequency (or on the 0 dB line when off)
    if (! freqs.empty() && handleActive (i))
    {
        const auto idx = (size_t) jlimit (0, (int) freqs.size() - 1,
                                          (int) std::round ((x - plotArea().getX()) / plotArea().getWidth() * (float) (freqs.size() - 1)));
        return { x, yFor (jlimit (-dbRange, dbRange, curves.filters[idx])) };
    }
    return { x, yFor (0.0f) };
}

int EqDisplay::hitHandle (Point<float> p) const
{
    int best = -1;
    float bestD = 12.0f;
    for (int i = 0; i < (int) handles.size(); ++i)
    {
        const float d = handlePos (i).getDistanceFrom (p);
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

String EqDisplay::readout (int i) const
{
    const auto& h = handles[(size_t) i];
    auto* fp = proc.apvts.getParameter (h.freqId);
    String s = String (h.name) + "  " + fp->getCurrentValueAsText();
    if (h.gainId != nullptr) s << "   " << proc.apvts.getParameter (h.gainId)->getCurrentValueAsText();
    if (h.qId != nullptr)    s << "   Q " << proc.apvts.getParameter (h.qId)->getCurrentValueAsText();
    return s;
}

void EqDisplay::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto a = plotArea();

    g.setColour (col::bg);
    g.fillRoundedRectangle (bounds, 5.0f);

    // grid
    g.setFont (font (9.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xFor (f);
        g.setColour (col::divider.withAlpha (0.8f));
        g.drawVerticalLine (roundToInt (x), a.getY(), a.getBottom());
        g.setColour (col::faint);
        g.drawText (f >= 1000 ? String ((int) (f / 1000)) + "k" : String ((int) f),
                    Rectangle<float> (x - 15, a.getBottom() + 1, 30, 12), Justification::centred);
    }
    // dB grid: pick a step that gives about four lines each side at the current zoom
    float step = 12.0f;
    for (float s : { 1.0f, 2.0f, 3.0f, 6.0f, 12.0f })
        if (dbRange / s <= 4.5f) { step = s; break; }
    for (float db = step; db < dbRange - 0.01f; db += step)
        for (float sgn : { 1.0f, -1.0f })
        {
            const float y = yFor (sgn * db);
            g.setColour (col::divider.withAlpha (0.6f));
            g.drawHorizontalLine (roundToInt (y), a.getX(), a.getRight());
            g.setColour (col::faint);
            g.drawText ((sgn > 0 ? "+" : "-") + String ((int) db), Rectangle<float> (a.getX() + 3, y - 6, 24, 12),
                        Justification::centredLeft);
        }
    g.setColour (col::faint);
    g.drawHorizontalLine (roundToInt (yFor (0.0f)), a.getX(), a.getRight());

    if (freqs.empty() || curves.total.size() != freqs.size()) return;

    auto makePath = [&] (const std::vector<float>& db, bool closeToZero)
    {
        Path p;
        const float y0 = yFor (0.0f);
        for (size_t i = 0; i < freqs.size(); ++i)
        {
            const float x = a.getX() + (float) i * a.getWidth() / (float) (freqs.size() - 1);
            const float y = jlimit (a.getY() - 2.0f, a.getBottom() + 2.0f, yFor (db[i]));
            if (i == 0) { if (closeToZero) { p.startNewSubPath (x, y0); p.lineTo (x, y); } else p.startNewSubPath (x, y); }
            else p.lineTo (x, y);
        }
        if (closeToZero) { p.lineTo (a.getRight(), y0); p.closeSubPath(); }
        return p;
    };

    g.saveState();
    g.reduceClipRegion (a.toNearestInt());

    // individual bands (only those doing something)
    const bool eqLive = curves.eqOn && curves.eqInPath;
    static const char* gainIds[] = { ParamID::lfGain, ParamID::lmfGain, ParamID::hmfGain, ParamID::hfGain };
    for (int b = 0; b < 4; ++b)
    {
        if (std::abs (value (gainIds[b])) < 0.05f) continue;
        const Colour c = handles[(size_t) b].colour.withMultipliedAlpha (eqLive ? 1.0f : 0.35f);
        g.setColour (c.withAlpha (eqLive ? 0.10f : 0.04f));
        g.fillPath (makePath (curves.bands[(size_t) b], true));
        g.setColour (c.withAlpha (eqLive ? 0.55f : 0.25f));
        g.strokePath (makePath (curves.bands[(size_t) b], false), PathStrokeType (1.0f));
    }

    // filters that have been moved to the sidechain: dashed, not part of the audio curve
    if (! curves.filtersInPath && (curves.hpOn || curves.lpOn))
    {
        Path dashed;
        PathStrokeType (1.0f).createDashedStroke (dashed, makePath (curves.filters, false), std::array<float, 2> { 3.0f, 3.0f }.data(), 2);
        g.setColour (col::muted.withAlpha (0.6f));
        g.fillPath (dashed);
    }

    // total response of the audio path
    g.setColour (col::accent.withAlpha (0.10f));
    g.fillPath (makePath (curves.total, true));
    g.setColour (col::text);
    g.strokePath (makePath (curves.total, false), PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
    g.restoreState();

    // handles
    for (int i = 0; i < (int) handles.size(); ++i)
    {
        const auto pos = handlePos (i);
        const bool active = handleActive (i);
        const bool focus = (i == hover || i == dragging);
        const float r = focus ? 6.0f : (i >= 4 ? 3.5f : 4.5f);
        const Colour c = active ? handles[(size_t) i].colour : col::faint;
        g.setColour (c.withAlpha (focus ? 1.0f : 0.9f));
        g.fillEllipse (Rectangle<float> (r * 2, r * 2).withCentre (pos));
        g.setColour (col::bg);
        g.drawEllipse (Rectangle<float> (r * 2, r * 2).withCentre (pos), 1.0f);
    }

    // status / readout
    g.setFont (font (10.0f, true));
    String status;
    if (! curves.eqOn)          status = "EQ OUT";
    else if (! curves.eqInPath) status = "EQ > S/C";
    if (! curves.filtersInPath) status << (status.isEmpty() ? "" : "   ") << "FLT > S/C";
    if (status.isNotEmpty())
    {
        g.setColour (col::yellow);
        g.drawText (status, a.reduced (8, 5), Justification::bottomRight);
    }
    const int shown = dragging >= 0 ? dragging : hover;
    if (shown >= 0)
    {
        g.setColour (col::text);
        g.drawText (readout (shown), a.reduced (30, 5), Justification::topLeft);
    }

    g.setColour (col::divider);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);
}

void EqDisplay::mouseMove (const MouseEvent& e)
{
    const int h = hitHandle (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
}

void EqDisplay::mouseExit (const MouseEvent&) { if (hover >= 0) { hover = -1; repaint(); } }

void EqDisplay::mouseDown (const MouseEvent& e)
{
    dragging = hitHandle (e.position);
    if (dragging < 0) return;
    const auto& h = handles[(size_t) dragging];
    proc.apvts.getParameter (h.freqId)->beginChangeGesture();
    if (h.gainId != nullptr) proc.apvts.getParameter (h.gainId)->beginChangeGesture();
    repaint();
}

void EqDisplay::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    const auto& h = handles[(size_t) dragging];
    setValue (h.freqId, (float) freqFor (e.position.x));      // the parameter range clamps it
    if (h.gainId != nullptr)
        setValue (h.gainId, jlimit (-20.0f, 20.0f, dbFor (e.position.y)));
    repaint();
}

void EqDisplay::mouseUp (const MouseEvent&)
{
    if (dragging < 0) return;
    const auto& h = handles[(size_t) dragging];
    proc.apvts.getParameter (h.freqId)->endChangeGesture();
    if (h.gainId != nullptr) proc.apvts.getParameter (h.gainId)->endChangeGesture();
    dragging = -1;
    repaint();
}

void EqDisplay::mouseDoubleClick (const MouseEvent& e)
{
    const int i = hitHandle (e.position);
    if (i < 0) return;
    const auto& h = handles[(size_t) i];
    auto* p = proc.apvts.getParameter (h.gainId != nullptr ? h.gainId : h.freqId);   // gain -> 0 dB, filter -> off
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->getDefaultValue());
    p->endChangeGesture();
}

void EqDisplay::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int i = hitHandle (e.position);
    if (i < 0 || handles[(size_t) i].qId == nullptr)
    {
        setRange (dbRange * std::exp (-w.deltaY * 0.8f));   // scroll on the graph = zoom the dB scale
        return;
    }
    auto* p = proc.apvts.getParameter (handles[(size_t) i].qId);
    p->beginChangeGesture();
    setValue (handles[(size_t) i].qId, value (handles[(size_t) i].qId) * std::exp (w.deltaY * 0.6f));
    p->endChangeGesture();
    repaint();
}

//==============================================================================
/** Process order + sidechain routing, shown as a drop-down panel. */
class RoutingPanel : public Component, private Timer
{
public:
    RoutingPanel (GritStripProcessor& p) : proc (p)
    {
        for (int row = 0; row < 3; ++row)
        {
            for (int dir = 0; dir < 2; ++dir)
            {
                auto& b = arrows[row][dir];
                b.setButtonText (dir == 0 ? CharPointer_UTF8 ("\xe2\x96\xb2") : CharPointer_UTF8 ("\xe2\x96\xbc"));
                b.onClick = [this, row, dir] { move (row, dir == 0 ? -1 : 1); };
                addAndMakeVisible (b);
            }
        }
        auto addToggle = [&] (TextButton& b, const char* id, const String& text)
        {
            b.setButtonText (text);
            b.setClickingTogglesState (true);
            b.setColour (TextButton::buttonOnColourId, col::accent);
            attachments.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b));
            addAndMakeVisible (b);
        };
        addToggle (fltSC, ParamID::filtersToSC, "FILTERS > S/C");
        addToggle (eqSC, ParamID::eqToSC, "EQ > S/C");
        addToggle (ext, ParamID::extSC, "EXT S/C");
        startTimerHz (10);
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (col::bg.withAlpha (0.98f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (col::divider.brighter (0.2f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

        g.setColour (col::muted);
        g.setFont (font (10.5f, true));
        g.drawText ("PROCESS ORDER", 16, 12, 200, 14, Justification::centredLeft);
        g.drawText ("SIDECHAIN", 16, 152, 200, 14, Justification::centredLeft);

        static const char* names[] = { "FILTERS", "EQ", "DYNAMICS" };
        const int o = currentOrder();
        for (int row = 0; row < 3; ++row)
        {
            auto line = Rectangle<int> (16, 34 + row * 34, getWidth() - 32, 28);
            g.setColour (col::surface);
            g.fillRoundedRectangle (line.toFloat(), 4.0f);
            g.setColour (col::faint);
            g.setFont (font (10.5f));
            g.drawText (String (row + 1), line.removeFromLeft (24), Justification::centred);
            g.setColour (col::text);
            g.setFont (font (11.5f, true));
            g.drawText (names[ProcessOrder::blocks[o][row]], line, Justification::centredLeft);
        }

        if (noteTicks > 0)
        {
            g.setColour (col::red);
            g.setFont (font (10.0f));
            g.drawText ("EQ > DYN > FLT isn't available", 16, 136, getWidth() - 32, 12, Justification::centredLeft);
        }

        // S/C listen indicator
        const bool listen = proc.apvts.getRawParameterValue (ParamID::scListen)->load() > 0.5f;
        auto ind = Rectangle<float> (16.0f, (float) getHeight() - 26.0f, 8.0f, 8.0f);
        g.setColour (listen ? col::accent : col::track);
        g.fillEllipse (ind);
        g.setColour (listen ? col::text : col::muted);
        g.setFont (font (10.5f, true));
        g.drawText ("S/C LISTEN", (int) ind.getRight() + 8, (int) ind.getY() - 3, 120, 14, Justification::centredLeft);
    }

    void resized() override
    {
        for (int row = 0; row < 3; ++row)
        {
            auto line = Rectangle<int> (16, 34 + row * 34, getWidth() - 32, 28).reduced (4, 3);
            arrows[row][1].setBounds (line.removeFromRight (26));
            line.removeFromRight (4);
            arrows[row][0].setBounds (line.removeFromRight (26));
        }
        auto r = Rectangle<int> (16, 172, getWidth() - 32, 24);
        fltSC.setBounds (r.removeFromLeft (104)); r.removeFromLeft (6);
        eqSC.setBounds (r.removeFromLeft (72));   r.removeFromLeft (6);
        ext.setBounds (r);
    }

private:
    int currentOrder() const
    {
        return jlimit (0, ProcessOrder::count - 1, roundToInt (proc.apvts.getRawParameterValue (ParamID::order)->load()));
    }

    void move (int row, int delta)
    {
        const int target = row + delta;
        if (! isPositiveAndBelow (target, 3)) return;
        int o[3] = { ProcessOrder::blocks[currentOrder()][0], ProcessOrder::blocks[currentOrder()][1],
                     ProcessOrder::blocks[currentOrder()][2] };
        std::swap (o[row], o[target]);
        const int idx = ProcessOrder::find (o);
        if (idx < 0) { noteTicks = 25; repaint(); return; }
        auto* p = proc.apvts.getParameter (ParamID::order);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) idx));
        p->endChangeGesture();
        repaint();
    }

    void timerCallback() override
    {
        if (noteTicks > 0 && --noteTicks == 0) repaint();
        repaint (0, getHeight() - 34, getWidth(), 34);
        repaint (0, 30, getWidth(), 110);
    }

    GritStripProcessor& proc;
    TextButton arrows[3][2];
    TextButton fltSC, eqSC, ext;
    std::vector<std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment>> attachments;
    int noteTicks = 0;
};
} // namespace ui

using namespace ui;

//==============================================================================
GritStripEditor::GritStripEditor (GritStripProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    using namespace ParamID;

    // ---- Header ----
    prevPreset = &action (CharPointer_UTF8 ("\xe2\x97\x80"), "Previous preset.", [this] { proc.stepPreset (-1); });
    presetName = &action ("Init", "Preset menu: factory and user presets, Save, Save As, Revert Changes and Delete. "
                                  "User presets are stored as files and can be organised in folders.", [this] { showPresetMenu(); });
    nextPreset = &action (CharPointer_UTF8 ("\xe2\x96\xb6"), "Next preset.", [this] { proc.stepPreset (1); });
    slotA = &action ("A", "A/B: switch between two settings to compare them.", [this] { proc.selectSlot (0); });
    slotB = &action ("B", "A/B: switch between two settings to compare them.", [this] { proc.selectSlot (1); });
    copyAB = &action ("A > B", "Copy the active A/B setting to the other slot.",
                      [this] { proc.copySlot (proc.getActiveSlot(), 1 - proc.getActiveSlot()); });
    undoBtn = &action ("UNDO", "Undo the last change.", [this] { proc.undoManager.undo(); });
    redoBtn = &action ("REDO", "Redo the last undone change.", [this] { proc.undoManager.redo(); });
    routingBtn = &action ("ROUTING", "Process order (filters, EQ, dynamics) and sidechain routing.", [this]
    {
        routing->setVisible (! routing->isVisible());
        routingBtn->setToggleState (routing->isVisible(), dontSendNotification);
    });
    toggle (hq, "HQ", col::accent, "HQ mode: 2x oversampling. Less aliasing from the dynamics and console grit, "
                                   "and even less EQ cramping. Adds a little latency and CPU.");
    helpBtn = &action ("?", "Contextual help: hover over any control to see what it does.", [this]
    {
        helpOn = ! helpOn;
        helpBtn->setToggleState (helpOn, dontSendNotification);
        helpLine = helpOn ? "Hover over a control to see what it does." : String();
        repaint (footer);
    });
    toggle (bypass, "BYPASS", col::red, "Bypass the whole plug-in.");
    for (auto* b : { slotA, slotB, routingBtn, helpBtn }) b->setColour (TextButton::buttonOnColourId, col::accent);

    // ---- Input ----
    knob (inTrim, "INPUT", col::white, true, "Input trim, +/-20 dB.");
    toggle (phase, CharPointer_UTF8 ("\xc3\x98"), col::accent, "Polarity invert.");
    segmented (consoleMode, { "OFF", "E", "B" }, col::accent,
               "Console grit. E: forward, odd-order upper-mid bite. B: warmer, transformer low-end and 2nd harmonic. "
               "Also adds VCA colour under compression and op-amp clipping when driven very hot.");
    knob (drive, "DRIVE", col::accent, false, "Drive into the console input stage, 0-24 dB. Level-compensated.");

    // ---- Filters & EQ ----
    toggle (eqOn, "IN", col::green, "EQ in/out.");
    toggle (eqE, "E", col::brown, "E-Series curves. Off = G-Series (default): proportional-Q mid bands and shelves with "
                                  "overshoot. E: constant-Q mid bands (narrow at low gain, good on drums), gentler shelves.");
    knob (hpf, "HPF", col::white, false, "High-pass filter, 18 dB/oct. Fully left = off.");
    knob (lpf, "LPF", col::white, false, "Low-pass filter, 12 dB/oct. Fully right = off.");
    knob (hfGain, "GAIN", col::red, true, "HF gain, +/-20 dB.");
    knob (hfFreq, "FREQ", col::red, false, "HF frequency, 1.5-22 kHz.");
    toggle (hfBell, "BELL", col::red, "Switch the HF shelf to a bell.");
    knob (hmfGain, "GAIN", col::green, true, "HMF gain, +/-20 dB.");
    knob (hmfFreq, "FREQ", col::green, false, "HMF frequency, 600 Hz-7 kHz.");
    knob (hmfQ, "Q", col::green, false, "HMF Q, 0.5-2.5.");
    knob (lmfGain, "GAIN", col::blue, true, "LMF gain, +/-20 dB.");
    knob (lmfFreq, "FREQ", col::blue, false, "LMF frequency, 200 Hz-2 kHz.");
    knob (lmfQ, "Q", col::blue, false, "LMF Q, 0.5-2.5.");
    knob (lfGain, "GAIN", col::brown, true, "LF gain, +/-20 dB.");
    knob (lfFreq, "FREQ", col::brown, false, "LF frequency, 40-600 Hz.");
    toggle (lfBell, "BELL", col::brown, "Switch the LF shelf to a bell.");

    // ---- Dynamics ----
    toggle (dynOn, "IN", col::green, "Dynamics in/out.");
    knob (compRatio, "RATIO", col::yellow, false, "Compression ratio, 1:1 to limiting.");
    knob (compThresh, "THRESH", col::yellow, false, "Compressor threshold. Also sets automatic make-up gain.");
    knob (compRelease, "RELEASE", col::yellow, false, "Compressor release, 0.1-4 s.");
    knob (compMix, "MIX", col::yellow, false, "Compressor mix for parallel compression: 0% dry, 100% fully compressed.");
    toggle (compFast, "FAST ATTACK", col::yellow, "Fixed fast attack. Off: attack adapts to the audio.");
    toggle (compPeak, "PEAK", col::yellow, "Peak detection with a hard knee. Off: RMS detection with a soft knee.");
    knob (gateRange, "RANGE", col::green, false, "Gate/expander depth, 0-40 dB.");
    knob (gateThresh, "THRESH", col::green, false, "Gate threshold. Opens here, closes a little lower (hysteresis).");
    knob (gateHold, "HOLD", col::green, false, "Delay before the gate starts to close.");
    knob (gateRelease, "RELEASE", col::green, false, "How quickly the gate closes (per 40 dB, so it interacts with RANGE).");
    toggle (gateFast, "FAST ATTACK", col::green, "Fast gate attack: 100 us per 40 dB instead of 1.5 ms.");
    toggle (gateExpand, "EXPAND", col::green, "2:1 downward expander instead of the 40:1 gate.");

    // ---- Drum gate ----
    toggle (dgOn, "IN", col::green, "Drum gate in/out. Defaults follow Ableton Live's 'Gated Drums' Gate preset.");
    knob (dgThresh, "THRESH", col::green, false, "Level that opens the drum gate.");
    knob (dgReturn, "RETURN", col::green, false, "How far below the threshold the signal must fall before the gate closes.");
    knob (dgFloor, "FLOOR", col::green, false, "Attenuation when the gate is closed. Fully left = silence.");
    knob (dgAttack, "ATTACK", col::green, false, "Time for the gate to open fully.");
    knob (dgHold, "HOLD", col::green, false, "Time the gate stays open after the signal falls below the threshold.");
    knob (dgRelease, "RELEASE", col::green, false, "Time for the gate to close fully.");
    segmented (dgKeyFilter, { "OFF", "LP", "BP", "HP" }, col::green, "Filter the gate's key so only part of the spectrum opens it.");
    knob (dgKeyFreq, "KEY FREQ", col::white, false, "Key filter frequency.");
    segmented (dgLookahead, { "0", "1", "10 ms" }, col::green, "Lookahead lets the gate open before the hit arrives. Adds latency.");
    toggle (dgFlip, "FLIP", col::green, "Invert the gate: pass only what is below the threshold.");
    toggle (dgExtKey, "EXT KEY", col::green, "Open the drum gate from the external sidechain input.");
    toggle (dgListen, "LISTEN", col::red, "Hear the drum gate's key signal.");

    // ---- Output ----
    knob (width, "WIDTH", col::white, false, "M/S width: 0 = mono, 1 = normal, 2 = extra wide. Stereo only.");
    knob (pan, "PAN", col::white, true, "Pan / balance. Stereo or mono-to-stereo only.");
    knob (outTrim, "TRIM", col::white, true, "Clean digital output trim after the fader, +/-20 dB.");
    toggle (solo, "SOLO", col::yellow, "Solo this channel: other GritStrip channels are cut.");
    toggle (cut, "CUT", col::red, "Cut (mute) this channel.");
    toggle (soloSafe, "SAFE", col::yellow, "Solo safe: don't cut this channel when others are soloed (use on buses).");
    action ("CLEAR", "Clear solo on all GritStrip channels.", [this] { proc.soloClearAll(); });
    toggle (scListen, "S/C", col::accent, "Sidechain listen: hear the compressor's sidechain signal.");

    faderSlider.setSliderStyle (Slider::LinearVertical);
    faderSlider.setTextBoxStyle (Slider::TextBoxBelow, false, 60, 16);
    faderSlider.setColour (Slider::textBoxTextColourId, col::muted);
    faderSlider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    faderAttachment = std::make_unique<APVTS::SliderAttachment> (proc.apvts, fader, faderSlider);
    faderSlider.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (faderSlider);
    helpText[&faderSlider] = "Channel fader, -inf to +12 dB, console scale.";

    for (auto* c : std::initializer_list<Component*> { &inMeter, &outMeter, &compLeds, &gateLeds, &drumGateBar })
        addAndMakeVisible (*c);
    helpText[&inMeter] = "Input level: left and right peak, with summed RMS alongside.";
    helpText[&outMeter] = "Output level: left and right peak, with summed RMS alongside.";
    helpText[&compLeds] = "Compressor gain reduction: 3, 6, 10, 14 and 20 dB.";
    helpText[&gateLeds] = "Gate/expander gain reduction: 4, 10, 20, 30 and 40 dB.";
    helpText[&drumGateBar] = "Drum gate attenuation.";

    addAndMakeVisible (eqDisplay);
    helpText[&eqDisplay] = "EQ curve: the exact response of the filters and EQ in the audio path. Drag a dot to set "
                           "frequency and gain, scroll on LMF/HMF to change Q, double-click to reset. "
                           "Scroll elsewhere on the graph, or use the scale button, to zoom the dB scale.";

    routing = std::make_unique<RoutingPanel> (proc);
    addChildComponent (*routing);

    addMouseListener (this, true);
    sendLookAndFeelChange();   // rebuild slider text boxes with this look-and-feel
    setSize (1320, 720);
    timerCallback();
    startTimerHz (30);
}

GritStripEditor::~GritStripEditor()
{
    stopTimer();
    removeMouseListener (this);
    setLookAndFeel (nullptr);
}

GritStripEditor::Knob& GritStripEditor::knob (const char* id, const String& label, Colour c, bool bipolar, const String& help)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 72, 16);
    k->slider.setColour (Slider::rotarySliderFillColourId, c);
    k->slider.setColour (Slider::textBoxTextColourId, col::muted);
    k->slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k->slider.getProperties().set ("bipolar", bipolar);
    k->slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k->slider.setMouseDragSensitivity (220);
    k->attachment = std::make_unique<APVTS::SliderAttachment> (proc.apvts, id, k->slider);
    if (auto* p = proc.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));

    k->label.setText (label, dontSendNotification);
    k->label.setJustificationType (Justification::centred);
    k->label.setFont (font (10.0f, true));
    k->label.setColour (Label::textColourId, col::muted);
    k->label.setInterceptsMouseClicks (false, false);

    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    helpText[&k->slider] = help;
    auto& ref = *k;
    knobs[id] = std::move (k);
    return ref;
}

TextButton& GritStripEditor::toggle (const char* id, const String& text, Colour c, const String& help)
{
    auto t = std::make_unique<Toggle>();
    t->button.setButtonText (text);
    t->button.setClickingTogglesState (true);
    t->button.setColour (TextButton::buttonOnColourId, c);
    t->attachment = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, id, t->button);
    addAndMakeVisible (t->button);
    helpText[&t->button] = help;
    auto& ref = t->button;
    toggles[id] = std::move (t);
    return ref;
}

TextButton& GritStripEditor::action (const String& text, const String& help, std::function<void()> onClick)
{
    auto b = std::make_unique<TextButton> (text);
    b->onClick = std::move (onClick);
    addAndMakeVisible (*b);
    helpText[b.get()] = help;
    actions.push_back (std::move (b));
    return *actions.back();
}

Segmented& GritStripEditor::segmented (const char* id, StringArray labels, Colour c, const String& help)
{
    auto s = std::make_unique<Segmented> (*proc.apvts.getParameter (id), std::move (labels), c);
    addAndMakeVisible (*s);
    helpText[s.get()] = help;
    auto& ref = *s;
    segments[id] = std::move (s);
    return ref;
}

void GritStripEditor::place (Knob& k, Rectangle<int> cell)
{
    k.label.setBounds (cell.removeFromTop (14));
    k.slider.setBounds (cell);
}

//==============================================================================
void GritStripEditor::paint (Graphics& g)
{
    g.fillAll (col::bg);

    // header & footer
    g.setColour (col::surface);
    g.fillRect (header);
    g.fillRect (footer);
    g.setColour (col::divider);
    g.drawHorizontalLine (header.getBottom(), 0.0f, (float) getWidth());
    g.drawHorizontalLine (footer.getY(), 0.0f, (float) getWidth());

    g.setColour (col::text);
    g.setFont (font (17.0f, true));
    g.drawText ("GRITSTRIP", header.withX (18).withWidth (120), Justification::centredLeft);
    const auto track = proc.getTrackName();
    g.setColour (col::muted);
    g.setFont (font (11.5f));
    g.drawText (track.isNotEmpty() ? track : String ("channel strip"), header.withX (128).withWidth (160), Justification::centredLeft);

    // column dividers
    g.setColour (col::divider);
    for (auto* c : { &colEq, &colDyn, &colGate, &colOut })
        g.drawVerticalLine (c->getX(), (float) c->getY() + 12.0f, (float) c->getBottom() - 12.0f);

    // column titles: centred over each section
    g.setFont (font (15.0f, true));
    auto title = [&] (Rectangle<int> c, const String& t)
    {
        g.setColour (col::text);
        g.drawText (t, c.getX(), c.getY() + 13, c.getWidth(), 22, Justification::centred);
    };
    title (colInput, "INPUT");
    title (colEq, "EQUALIZER");
    title (colDyn, "DYNAMICS");
    title (colGate, "DRUM GATE");
    title (colOut, "OUTPUT");

    // captions (row labels, sub-headings)
    for (auto& c : captions)
    {
        auto r = c.r;
        if (c.dot != Colour())
        {
            g.setColour (c.dot);
            g.fillEllipse (r.removeFromLeft (8).withSizeKeepingCentre (6, 6).toFloat());
            r.removeFromLeft (4);
        }
        g.setColour (col::muted);
        g.setFont (font (10.0f, true));
        g.drawText (c.text, r, Justification::centredLeft);
    }

    // routing summary
    {
        String s = ProcessOrder::names[jlimit (0, ProcessOrder::count - 1,
                                               roundToInt (proc.apvts.getRawParameterValue (ParamID::order)->load()))];
        auto flag = [&] (const char* id, const char* t) { if (proc.apvts.getRawParameterValue (id)->load() > 0.5f) s << "   " << t; };
        flag (ParamID::filtersToSC, "FLT>S/C");
        flag (ParamID::eqToSC, "EQ>S/C");
        flag (ParamID::extSC, "EXT S/C");
        g.setColour (col::faint);
        g.setFont (font (10.0f, true));
        g.drawText ("ROUTING", routeSummary.withWidth (60), Justification::centredLeft);
        g.setColour (col::muted);
        g.drawText (s, routeSummary.withTrimmedLeft (62), Justification::centredLeft);
    }

    if (proc.outputMuted.load() && proc.apvts.getRawParameterValue (ParamID::cut)->load() < 0.5f)
    {
        g.setColour (col::yellow);
        g.setFont (font (10.0f, true));
        g.drawText ("CUT BY SOLO", colOut.getX() + 16, colOut.getBottom() - 70, 120, 14, Justification::centredLeft);
    }

    // footer: help line + version
    g.setColour (helpOn ? col::text : col::faint);
    g.setFont (font (11.0f));
    g.drawText (helpLine, footer.reduced (18, 0).withTrimmedRight (120), Justification::centredLeft);
    g.setColour (col::faint);
    g.drawText (String ("v") + JucePlugin_VersionString, footer.reduced (18, 0), Justification::centredRight);
}

void GritStripEditor::resized()
{
    using namespace ParamID;
    captions.clear();

    auto area = getLocalBounds();
    header = area.removeFromTop (48);
    footer = area.removeFromBottom (26);

    // ---- Header ----
    {
        auto h = header.reduced (14, 12);
        toggles[bypass]->button.setBounds (h.removeFromRight (70)); h.removeFromRight (6);
        helpBtn->setBounds (h.removeFromRight (24)); h.removeFromRight (6);
        toggles[hq]->button.setBounds (h.removeFromRight (40)); h.removeFromRight (6);
        routingBtn->setBounds (h.removeFromRight (76)); h.removeFromRight (18);
        redoBtn->setBounds (h.removeFromRight (50)); h.removeFromRight (4);
        undoBtn->setBounds (h.removeFromRight (50)); h.removeFromRight (18);
        copyAB->setBounds (h.removeFromRight (52)); h.removeFromRight (4);
        slotB->setBounds (h.removeFromRight (26)); h.removeFromRight (4);
        slotA->setBounds (h.removeFromRight (26)); h.removeFromRight (18);
        nextPreset->setBounds (h.removeFromRight (24)); h.removeFromRight (4);
        presetName->setBounds (h.removeFromRight (230)); h.removeFromRight (4);
        prevPreset->setBounds (h.removeFromRight (24));
    }

    colInput = area.removeFromLeft (124);
    colEq    = area.removeFromLeft (306);
    colDyn   = area.removeFromLeft (336);
    colGate  = area.removeFromLeft (252);
    colOut   = area;

    auto powerIn = [&] (Rectangle<int> c, const char* id) { toggles[id]->button.setBounds (c.getRight() - 16 - 40, c.getY() + 14, 40, 20); };
    constexpr int kh = 84;   // knob cell height

    // ---- Input ----
    {
        auto r = colInput.reduced (14, 0).withTrimmedTop (46);
        place (*knobs[inTrim], r.removeFromTop (kh).withSizeKeepingCentre (80, kh));
        r.removeFromTop (6);
        toggles[phase]->button.setBounds (r.removeFromTop (22).withSizeKeepingCentre (44, 22));
        r.removeFromTop (22);
        captions.push_back ({ r.removeFromTop (14), "CONSOLE", {} });
        r.removeFromTop (4);
        segments[consoleMode]->setBounds (r.removeFromTop (22));
        r.removeFromTop (12);
        place (*knobs[drive], r.removeFromTop (kh).withSizeKeepingCentre (80, kh));
    }

    // ---- EQ ----
    {
        powerIn (colEq, eqOn);
        toggles[eqE]->button.setBounds (colEq.getRight() - 16 - 40 - 6 - 30, colEq.getY() + 14, 30, 20);
        auto r = colEq.reduced (16, 0).withTrimmedTop (46);
        eqDisplay.setBounds (r.removeFromTop (150));
        r.removeFromTop (14);
        struct Row { const char* label; Colour dot; const char* a; const char* b; const char* c; };
        const Row rows[] = {
            { "FILTERS", col::white, hpf, lpf, nullptr },
            { "HF", col::red, hfGain, hfFreq, hfBell },
            { "HMF", col::green, hmfGain, hmfFreq, hmfQ },
            { "LMF", col::blue, lmfGain, lmfFreq, lmfQ },
            { "LF", col::brown, lfGain, lfFreq, lfBell },
        };
        for (auto& row : rows)
        {
            auto line = r.removeFromTop (kh);
            auto labelArea = line.removeFromLeft (58);
            captions.push_back ({ labelArea.withSizeKeepingCentre (58, 14).translated (0, -6), row.label, row.dot });
            const int cw = line.getWidth() / 3;
            place (*knobs[row.a], line.removeFromLeft (cw));
            place (*knobs[row.b], line.removeFromLeft (cw));
            if (row.c != nullptr)
            {
                if (auto it = knobs.find (row.c); it != knobs.end()) place (*it->second, line);
                else toggles[row.c]->button.setBounds (line.withSizeKeepingCentre (56, 22).translated (0, -6));
            }
            r.removeFromTop (2);
        }
    }

    // ---- Dynamics ----
    {
        powerIn (colDyn, dynOn);
        auto r = colDyn.reduced (16, 0).withTrimmedTop (46);
        auto section = [&] (const char* caption, std::array<const char*, 4> ids, LedMeter& leds, const char* b1, const char* b2)
        {
            captions.push_back ({ r.removeFromTop (14), caption, {} });
            auto row = r.removeFromTop (kh);
            leds.setBounds (row.removeFromRight (10).withTrimmedTop (16).withTrimmedBottom (18));
            row.removeFromRight (8);
            const int cw = row.getWidth() / 4;
            for (auto* id : ids) place (*knobs[id], row.removeFromLeft (cw));
            r.removeFromTop (6);
            auto btns = r.removeFromTop (22);
            toggles[b1]->button.setBounds (btns.removeFromLeft (100)); btns.removeFromLeft (6);
            toggles[b2]->button.setBounds (btns.removeFromLeft (76));
            r.removeFromTop (20);
        };
        section ("COMPRESSOR", { compRatio, compThresh, compRelease, compMix }, compLeds, compFast, compPeak);
        section ("GATE / EXPANDER", { gateRange, gateThresh, gateHold, gateRelease }, gateLeds, gateFast, gateExpand);
        routeSummary = Rectangle<int> (colDyn.getX() + 16, colDyn.getBottom() - 34, colDyn.getWidth() - 32, 18);
    }

    // ---- Drum gate ----
    {
        powerIn (colGate, dgOn);
        auto r = colGate.reduced (16, 0).withTrimmedTop (46);
        drumGateBar.setBounds (r.removeFromTop (4));
        r.removeFromTop (8);
        for (auto ids : { std::array<const char*, 3> { dgThresh, dgReturn, dgFloor },
                          std::array<const char*, 3> { dgAttack, dgHold, dgRelease } })
        {
            auto row = r.removeFromTop (kh);
            const int cw = row.getWidth() / 3;
            for (auto* id : ids) place (*knobs[id], row.removeFromLeft (cw));
            r.removeFromTop (2);
        }
        r.removeFromTop (8);
        auto keyRow = r.removeFromTop (kh);
        place (*knobs[dgKeyFreq], keyRow.removeFromRight (keyRow.getWidth() / 3));
        keyRow.removeFromRight (8);
        captions.push_back ({ keyRow.removeFromTop (14), "KEY FILTER", {} });
        keyRow.removeFromTop (4);
        segments[dgKeyFilter]->setBounds (keyRow.removeFromTop (22));
        keyRow.removeFromTop (8);
        captions.push_back ({ keyRow.removeFromTop (14), "LOOKAHEAD", {} });
        keyRow.removeFromTop (4);
        segments[dgLookahead]->setBounds (keyRow.removeFromTop (22));
        r.removeFromTop (14);
        auto btns = r.removeFromTop (22);
        const int bw = (btns.getWidth() - 12) / 3;
        toggles[dgFlip]->button.setBounds (btns.removeFromLeft (bw)); btns.removeFromLeft (6);
        toggles[dgExtKey]->button.setBounds (btns.removeFromLeft (bw)); btns.removeFromLeft (6);
        toggles[dgListen]->button.setBounds (btns);
    }

    // ---- Output ----
    {
        auto r = colOut.reduced (16, 0).withTrimmedTop (46);
        auto btns = r.removeFromBottom (22);
        r.removeFromBottom (40);

        // meters
        auto meters = r.removeFromLeft (70);
        captions.push_back ({ meters.removeFromBottom (14).withWidth (30), "IN", {} });
        captions.push_back ({ Rectangle<int> (meters.getX() + 38, meters.getBottom(), 30, 14), "OUT", {} });
        inMeter.setBounds (meters.removeFromLeft (28).withTrimmedBottom (4));
        meters.removeFromLeft (10);
        outMeter.setBounds (meters.removeFromLeft (28).withTrimmedBottom (4));
        r.removeFromLeft (10);

        // fader
        faderArea = r.removeFromLeft (76);
        faderSlider.setBounds (faderArea);
        r.removeFromLeft (6);

        // knobs
        place (*knobs[width], r.removeFromTop (kh).withSizeKeepingCentre (80, kh));
        place (*knobs[pan], r.removeFromTop (kh).withSizeKeepingCentre (80, kh));
        place (*knobs[outTrim], r.removeFromTop (kh).withSizeKeepingCentre (80, kh));

        const int bw = (btns.getWidth() - 4 * 5) / 5;
        auto* clearBtn = actions.back().get();
        for (auto* b : { &toggles[solo]->button, &toggles[cut]->button, &toggles[soloSafe]->button,
                         clearBtn, &toggles[scListen]->button })
        {
            b->setBounds (btns.removeFromLeft (bw));
            btns.removeFromLeft (5);
        }
    }

    routing->setBounds (routingBtn->getX() - 150, header.getBottom() + 6, 300, 236);
}

void GritStripEditor::mouseEnter (const MouseEvent& e)
{
    if (! helpOn) return;
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        if (auto it = helpText.find (c); it != helpText.end())
        {
            helpLine = it->second;
            repaint (footer);
            return;
        }
}

void GritStripEditor::mouseDown (const MouseEvent& e)
{
    // click on the routing summary opens the routing panel; clicking elsewhere closes it
    if (e.eventComponent == this && routeSummary.contains (e.getPosition()))
    {
        routingBtn->triggerClick();
        return;
    }
    if (routing->isVisible() && ! routing->isParentOf (e.eventComponent) && e.eventComponent != routing.get()
        && e.eventComponent != routingBtn)
    {
        routing->setVisible (false);
        routingBtn->setToggleState (false, dontSendNotification);
    }
}

//==============================================================================
void GritStripEditor::showPresetMenu()
{
    auto list = proc.getPresetList();
    const int current = proc.getCurrentPresetIndex();

    PopupMenu menu;
    std::map<String, PopupMenu> folders;
    StringArray folderOrder;
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& name = list[(size_t) i].name;
        if (name.contains ("/"))
        {
            const auto folder = name.upToFirstOccurrenceOf ("/", false, false);
            if (! folderOrder.contains (folder)) folderOrder.add (folder);
            folders[folder].addItem (i + 1, name.fromFirstOccurrenceOf ("/", false, false), true, i == current);
        }
        else
            menu.addItem (i + 1, name, true, i == current);
    }
    for (auto& f : folderOrder)
        menu.addSubMenu (f, folders[f], true, nullptr, false);

    menu.addSeparator();
    menu.addItem (10001, "Save", proc.canSaveOverCurrent() && proc.isPresetModified());
    menu.addItem (10002, "Save As...");
    menu.addItem (10003, "Revert Changes", proc.isPresetModified() && current >= 0);
    menu.addItem (10004, "Delete", proc.canSaveOverCurrent());
    menu.addSeparator();
    menu.addItem (10005, "Show Preset Folder");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (presetName).withMinimumWidth (presetName->getWidth()),
        [safe = Component::SafePointer<GritStripEditor> (this), list] (int result)
        {
            if (safe == nullptr || result == 0) return;
            auto& ed = *safe;
            if (result <= (int) list.size()) { ed.proc.loadPreset (result - 1); return; }
            switch (result)
            {
                case 10001: ed.proc.saveUserPreset (ed.proc.getCurrentPresetName()); break;
                case 10002: ed.saveAsDialog(); break;
                case 10003: ed.proc.revertPreset(); break;
                case 10004:
                    AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon)
                                               .withTitle ("Delete Preset")
                                               .withMessage ("Move \"" + ed.proc.getCurrentPresetName() + "\" to the Trash?")
                                               .withButton ("Delete").withButton ("Cancel")
                                               .withAssociatedComponent (&ed),
                                           [safe] (int r) { if (safe != nullptr && r == 1) safe->proc.deleteCurrentPreset(); });
                    break;
                case 10005:
                {
                    auto folder = GritStripProcessor::getUserPresetFolder();
                    folder.createDirectory();
                    folder.revealToUser();
                    break;
                }
                default: break;
            }
        });
}

void GritStripEditor::saveAsDialog()
{
    auto* w = new AlertWindow ("Save Preset", "Name (use Folder/Name to file it in a folder):", MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.getCurrentPresetName().fromLastOccurrenceOf ("/", false, false));
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create (
        [safe = Component::SafePointer<GritStripEditor> (this), w] (int r)
        {
            if (safe != nullptr && r == 1)
                safe->proc.saveUserPreset (w->getTextEditorContents ("name"));
        }), true);
}

void GritStripEditor::timerCallback()
{
    inMeter.update (proc.inMeter);
    outMeter.update (proc.outMeter);
    compLeds.setReductionDb (proc.compGrDb.exchange (0.0f));
    gateLeds.setReductionDb (proc.gateGrDb.exchange (0.0f));
    drumGateBar.setDb (proc.drumGateDb.exchange (0.0f));

    presetName->setButtonText (proc.getCurrentPresetName() + (proc.isPresetModified() ? " *" : ""));
    slotA->setToggleState (proc.getActiveSlot() == 0, dontSendNotification);
    slotB->setToggleState (proc.getActiveSlot() == 1, dontSendNotification);
    copyAB->setButtonText (proc.getActiveSlot() == 0 ? "A > B" : "B > A");
    undoBtn->setEnabled (proc.undoManager.canUndo());
    redoBtn->setEnabled (proc.undoManager.canRedo());

    const bool stereoOut = ! proc.isMonoOutput();
    knobs[ParamID::pan]->slider.setEnabled (stereoOut);
    knobs[ParamID::width]->slider.setEnabled (stereoOut && proc.getMainBusNumInputChannels() > 1);

    if (++slowTick % 10 == 0)
    {
        repaint (header.withWidth (300));
        repaint (routeSummary);
        repaint (colOut.withTrimmedTop (colOut.getHeight() - 80));
    }
}
