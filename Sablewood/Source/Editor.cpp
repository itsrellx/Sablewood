#include "Editor.h"
using namespace juce;
namespace
{
const Colour ink { 0xff16211f }, panel { 0xff1e2d2a }, line { 0xff33463f }, bone { 0xffeee6d3 }, dim { 0xff9aa99f }, ember { 0xfff0653a }, ochre { 0xffd9a441 };
constexpr int W = 1080, H = 660, listW = 232, keysH = 92, harpH = 176;
Font face(float h, bool bold = false) { return Font(FontOptions(h, bold ? Font::bold : Font::plain)); }
Font serif(float h) { return Font(FontOptions(Font::getDefaultSerifFontName(), h, Font::plain)); }
bool isBlack(int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
}

SableLook::SableLook()
{
    setColour(PopupMenu::backgroundColourId, panel); setColour(PopupMenu::textColourId, bone);
    setColour(PopupMenu::highlightedBackgroundColourId, ember); setColour(PopupMenu::highlightedTextColourId, ink);
    setColour(ComboBox::textColourId, bone); setColour(ComboBox::arrowColourId, dim);
    setColour(TextButton::textColourOffId, bone); setColour(TextButton::textColourOnId, bone);
    setColour(ScrollBar::thumbColourId, line.brighter(.3f)); setColour(BubbleComponent::backgroundColourId, bone);
    setColour(TooltipWindow::textColourId, ink); setColour(BubbleComponent::outlineColourId, bone);
}
void SableLook::drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    auto b = Rectangle<int>(x, y, w, h).toFloat(); const float d = jmin(b.getWidth(), b.getHeight()) - 6; b = b.withSizeKeepingCentre(d, d);
    const auto c = b.getCentre(); const float r = d * .5f, a = a0 + pos * (a1 - a0);
    const bool bi = s.getName() == "bi"; const float from = bi ? (a0 + a1) * .5f : a0;
    Path t; t.addCentredArc(c.x, c.y, r, r, 0, a0, a1, true); g.setColour(line); g.strokePath(t, PathStrokeType(3.f, PathStrokeType::curved, PathStrokeType::rounded));
    if (std::abs(a - from) > .02f) { Path v; v.addCentredArc(c.x, c.y, r, r, 0, jmin(from, a), jmax(from, a), true); g.setColour(ember); g.strokePath(v, PathStrokeType(3.f, PathStrokeType::curved, PathStrokeType::rounded)); }
    const auto cap = b.reduced(6.5f); g.setColour(s.isMouseOverOrDragging() ? Colours::white : bone); g.fillEllipse(cap);
    g.setColour(ink); g.drawLine({ c.getPointOnCircumference(cap.getWidth() * .16f, a), c.getPointOnCircumference(cap.getWidth() * .44f, a) }, 2.4f);
}
void SableLook::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down)
{ auto r = b.getLocalBounds().toFloat().reduced(.5f); g.setColour(down ? ember.darker(.3f) : over ? line : panel); g.fillRoundedRectangle(r, 4); g.setColour(line); g.drawRoundedRectangle(r, 4, 1); }
void SableLook::drawComboBox(Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& b)
{ auto r = Rectangle<int>(w, h).toFloat().reduced(.5f); g.setColour(b.isMouseOver(true) ? line : panel); g.fillRoundedRectangle(r, 4); g.setColour(line); g.drawRoundedRectangle(r, 4, 1);
  Path p; p.addTriangle((float) w - 20, h * .42f, (float) w - 10, h * .42f, (float) w - 15, h * .62f); g.setColour(dim); g.fillPath(p); }

void Harp::tick()
{ phase += .9f; bool dirty = false; for (int i = 0; i < 88; ++i) { const float t = jlimit(0.f, 1.f, std::pow(proc.engine.meters[(size_t) (i + 21)].load(std::memory_order_relaxed) * 4.f, .55f)); if (t > .004f || amp[i] > .004f) dirty = true; amp[i] += .45f * (t - amp[i]); if (t == 0 && amp[i] < .004f) amp[i] = 0; } if (dirty) repaint(); }
void Harp::paint(Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    for (int i = 0; i < 88; ++i)
    {
        const float u = (i + .5f) / 88.f, x = u * w, top = 8 + (h - 46) * (1 - std::pow(1 - u * .985f, 1.9f)) * .86f, a = amp[i];   // bridge curve, long bass to short treble
        const float thick = i < 20 ? 2.2f - i * .05f : 1.f; const Colour base = i < 20 ? ochre.withAlpha(.62f) : bone.withAlpha(.34f);
        g.setColour(ink.brighter(.35f)); g.fillEllipse(x - 1.6f, top - 1.6f, 3.2f, 3.2f);
        if (a <= .004f) { g.setColour(base); g.drawLine(x, top, x, h, thick); continue; }
        const float sway = a * 7.5f; const Colour hot = base.interpolatedWith(ember, jmin(1.f, .35f + a)).withAlpha(jmin(1.f, .55f + a));
        Path blur; blur.startNewSubPath(x, top); blur.quadraticTo(x - sway, (top + h) * .5f, x, h); blur.quadraticTo(x + sway, (top + h) * .5f, x, top); g.setColour(hot.withMultipliedAlpha(.22f)); g.fillPath(blur);
        const float o = sway * std::sin(phase * (1.6f + u) + i); Path p; p.startNewSubPath(x, top); p.quadraticTo(x + o, (top + h) * .5f, x, h); g.setColour(hot); g.strokePath(p, PathStrokeType(thick + .4f));
    }
}

Rectangle<float> Keys::keyRect(int n) const
{
    static const int whites[12] = { 0,0,1,1,2,3,3,4,4,5,5,6 }; static const float off[12] = { 0,.60f,0,.78f,0,0,.57f,0,.68f,0,.80f,0 };
    const float ww = getWidth() / 52.f; const int oct = n / 12 - 1, idx = whites[n % 12] + oct * 7 - 5;
    return isBlack(n) ? Rectangle<float>((idx + off[n % 12]) * ww, 0, ww * .62f, getHeight() * .62f) : Rectangle<float>(idx * ww, 0, ww, (float) getHeight());
}
int Keys::noteAt(Point<float> p) const
{ for (int pass = 0; pass < 2; ++pass) for (int n = 21; n <= 108; ++n) if (isBlack(n) == (pass == 0) && keyRect(n).contains(p)) return n; return -1; }
void Keys::play(const MouseEvent& e)
{ const int n = noteAt(e.position); if (n == held) return; stop(); if (n < 0) return; held = n; proc.screenNote(n, jlimit(.15f, 1.f, .2f + .85f * e.position.y / keyRect(n).getHeight())); repaint(); }
void Keys::stop() { if (held >= 0) proc.screenNote(held, 0); held = -1; repaint(); }
void Keys::paint(Graphics& g)
{
    for (int pass = 0; pass < 2; ++pass) for (int n = 21; n <= 108; ++n)
    {
        if (isBlack(n) != (pass == 1)) continue;
        const auto r = keyRect(n); const float lit = jlimit(0.f, 1.f, std::pow(proc.engine.meters[(size_t) n].load(std::memory_order_relaxed) * 4.f, .5f));
        g.setColour((pass ? ink.darker(.4f) : bone).interpolatedWith(ember, lit)); g.fillRoundedRectangle(pass ? r : r.reduced(.7f, 0), 2.f);
        if (n % 12 == 0) { g.setColour(ink.withAlpha(.55f)); g.setFont(face(9.5f)); g.drawText("C" + String(n / 12 - 1), r.toNearestInt().removeFromBottom(15), Justification::centred); }
    }
}

SablewoodEditor::SablewoodEditor(SablewoodProcessor& p) : AudioProcessorEditor(p), proc(p), harp(p), keys(p)
{
    setLookAndFeel(&look); addAndMakeVisible(canvas); canvas.setInterceptsMouseClicks(false, true);
    canvas.addAndMakeVisible(list); list.setRowHeight(25); list.setColour(ListBox::backgroundColourId, Colours::transparentBlack); list.setTitle("Presets");
    canvas.addAndMakeVisible(harp); canvas.addAndMakeVisible(keys); canvas.addAndMakeVisible(model); model.setTitle("Instrument");
    for (int i = 0; i < sable::numModels; ++i) model.addItem(sable::modelNames[i], i + 1);
    modelA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, "model", model);
    for (auto* b : { &prev, &next, &saveBtn }) canvas.addAndMakeVisible(b);
    prev.setTitle("Previous preset"); next.setTitle("Next preset"); prev.onClick = [this] { step(-1); }; next.onClick = [this] { step(1); }; saveBtn.onClick = [this] { save(); };
    for (int i = 0; i < sable::numParams; ++i)
    {
        auto& k = knobs[(size_t) i]; const auto& info = sable::paramInfo[i];
        k.s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag); k.s.setTextBoxStyle(Slider::NoTextBox, true, 0, 0);
        k.s.setName(i == sable::Low || i == sable::High ? "bi" : ""); k.s.setTitle(info.name);
        k.l.setFont(face(12.5f)); k.l.setColour(Label::textColourId, bone.withAlpha(.86f)); k.l.setJustificationType(Justification::centred); k.l.setInterceptsMouseClicks(false, false);
        canvas.addAndMakeVisible(k.s); canvas.addAndMakeVisible(k.l);
        k.a = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state, info.id, k.s); k.s.setDoubleClickReturnValue(true, info.def);
    }
    rebuild(); setResizable(true, true); setResizeLimits(W * 2 / 3, H * 2 / 3, W * 2, H * 2); getConstrainer()->setFixedAspectRatio((double) W / H); setSize(W, H); startTimerHz(30);
}
SablewoodEditor::~SablewoodEditor() { setLookAndFeel(nullptr); }

void SablewoodEditor::rebuild()
{
    rows.clear(); String cat; const auto& ps = sable::presets();
    const auto mine = proc.userPresets(); if (!mine.isEmpty()) { rows.add({ "Yours", -1, true, false }); for (auto& n : mine) rows.add({ n, -1, false, true }); }
    for (int i = 0; i < (int) ps.size(); ++i) { if (cat != ps[(size_t) i].category) { cat = ps[(size_t) i].category; rows.add({ cat, -1, true, false }); } rows.add({ ps[(size_t) i].name, i, false, false }); }
    list.updateContent(); shown = {}; list.repaint();
}
void SablewoodEditor::choose(int r)
{ if (!isPositiveAndBelow(r, rows.size()) || rows[r].header) return; if (rows[r].user) proc.loadUser(proc.userFolder().getChildFile(rows[r].text + ".sablewood")); else proc.setCurrentProgram(rows[r].preset); }
void SablewoodEditor::step(int d)
{ int r = 0; for (int i = 0; i < rows.size(); ++i) if (!rows[i].header && rows[i].text == proc.title()) { r = i; break; }
  for (int i = 0; i < rows.size(); ++i) { r = (r + d + rows.size()) % rows.size(); if (!rows[r].header) break; } choose(r); }
void SablewoodEditor::save()
{
    proc.userFolder().createDirectory();
    chooser = std::make_unique<FileChooser>("Save preset", proc.userFolder().getChildFile(proc.title() + ".sablewood"), "*.sablewood");
    chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [safe = Component::SafePointer<SablewoodEditor>(this)](const FileChooser& c)
        { if (safe == nullptr || c.getResult() == File()) return;
          if (!safe->proc.saveUser(c.getResult().withFileExtension("sablewood"))) AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "Preset not saved", "That folder can't be written to. Choose another location.");
          safe->rebuild(); });
}
void SablewoodEditor::timerCallback()
{
    harp.tick(); keys.repaint();
    if (shown != proc.title())
    { shown = proc.title(); for (int i = 0; i < rows.size(); ++i) if (!rows[i].header && rows[i].text == shown) { list.selectRow(i); break; } repaint(); }
    for (int i = 0; i < sable::numParams; ++i)
    { auto& k = knobs[(size_t) i]; const String t = k.s.isMouseOverOrDragging() ? k.s.getTextFromValue(k.s.getValue()) : String(sable::paramInfo[i].name); if (k.l.getText() != t) k.l.setText(t, dontSendNotification); }
}
void SablewoodEditor::paintListBoxItem(int r, Graphics& g, int w, int h, bool sel)
{
    if (!isPositiveAndBelow(r, rows.size())) return; const auto& row = rows.getReference(r);
    if (row.header) { g.setColour(ochre); g.setFont(serif(16.f)); g.drawText(row.text, 16, 0, w - 24, h - 2, Justification::bottomLeft); return; }
    if (sel) { g.setColour(ember); g.fillRoundedRectangle(8.f, 1.f, w - 18.f, h - 2.f, 4); }
    g.setColour(sel ? ink : bone.withAlpha(.9f)); g.setFont(face(14.f)); g.drawText(row.text, 16, 0, w - 32, h, Justification::centredLeft);
}
void SablewoodEditor::paint(Graphics& g)
{
    g.fillAll(ink); g.addTransform(AffineTransform::scale(getWidth() / (float) W));
    g.setColour(panel); g.fillRect(0, 0, listW, H - keysH);
    g.setColour(bone); g.setFont(serif(23.f)); g.drawText("Sablewood Keys", 16, 12, listW - 24, 30, Justification::centredLeft);
    g.setFont(serif(36.f)); g.drawText(proc.title(), listW + 26, 12, 470, 46, Justification::centredLeft);
    const char* names[3] = { "Instrument", "Layer and colour", "Space" };
    for (int i = 0; i < 3; ++i) { const int y = 66 + harpH + 14 + i * 104; g.setColour(line); g.fillRect(listW + 26, y, W - listW - 52, 1); g.setColour(ochre); g.setFont(serif(15.f)); g.drawText(names[i], listW + 26, y + 4, 200, 18, Justification::centredLeft); }
}
void SablewoodEditor::resized()
{
    canvas.setTransform(AffineTransform::scale(getWidth() / (float) W)); canvas.setBounds(0, 0, W, H);
    list.setBounds(0, 48, listW, H - keysH - 54); harp.setBounds(listW + 26, 66, W - listW - 52, harpH);
    model.setBounds(W - 26 - 336, 20, 160, 30); prev.setBounds(W - 26 - 166, 20, 40, 30); next.setBounds(W - 26 - 120, 20, 40, 30); saveBtn.setBounds(W - 26 - 70, 20, 70, 30);
    const int cw = (W - listW - 52) / 8;
    for (int i = 0; i < sable::numParams; ++i) { const int x = listW + 26 + (i % 8) * cw, y = 66 + harpH + 14 + (i / 8) * 104 + 20; knobs[(size_t) i].s.setBounds(x + (cw - 60) / 2, y + 2, 60, 58); knobs[(size_t) i].l.setBounds(x, y + 60, cw, 18); }
    keys.setBounds(0, H - keysH, W, keysH);
}
