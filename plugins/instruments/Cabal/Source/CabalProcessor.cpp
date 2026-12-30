#include "CabalProcessor.h"
#include "CabalModPresets.h"
#include "CabalModules.h"
#include "CabalEditor.h"
#include "CabalCompose.h"

using namespace cnc;
using Lock = juce::ScopedLock;

namespace
{
    template <class D> auto playOn (D& d, bool on, int) -> decltype (d.play (on), true) { d.play (on); return true; }
    template <class D> bool playOn (D&, bool, long) { return false; }
    template <class D> constexpr auto canPlay (int) -> decltype (std::declval<D&>().play (true), true) { return true; }
    template <class D> constexpr bool canPlay (long) { return false; }
    template <int N> bool same (const Curve<N>& a, const Curve<N>& b) { if (a.n != b.n) return false; for (int i = 0; i < a.n && i < N; ++i) { const auto &p = a.p[(size_t) i], &q = b.p[(size_t) i]; if (p.x != q.x || p.y != q.y || p.bend != q.bend) return false; } return true; }
    bool same (const LayerData& a, const LayerData& b)
    {
        if (a.sound != b.sound || a.zones.size() != b.zones.size() || a.slices != b.slices || a.sliceFx != b.sliceFx || a.drawn != b.drawn || ! same (a.curve, b.curve)) return false; for (size_t i = 0; i < 4; ++i) if (! same (a.opEnv[i], b.opEnv[i])) return false;
        for (size_t i = 0; i < a.zones.size(); ++i) { const auto &x = a.zones[i], &y = b.zones[i]; if (x.sound != y.sound || x.keyLo != y.keyLo || x.keyHi != y.keyHi || x.velLo != y.velLo || x.velHi != y.velHi || x.root != y.root || x.robin != y.robin) return false; } return true;
    }
    juce::String words (const std::string& s) { return juce::String::fromUTF8 (s.c_str(), (int) s.size()); }
    const char* const kStateTag = "CabalState"; const char* const kOtherTag = "CabalOther"; const char* const kExt = ".aspreset";
}

CabalProcessor::CabalProcessor()
{
    for (int i = 0; i < kNumParams; ++i)
    {
        par[(size_t) i] = apvts.getParameter (control (i).id);
        // the kit gives every continuous parameter steps of 0.01, too coarse for dials of 0..1 and times of 2 ms: this instrument's are smooth
        if (auto* f = dynamic_cast<juce::AudioParameterFloat*> (par[(size_t) i]); f != nullptr && control (i).step < 1.0f) { f->range.interval = 0.0f; f->setValueNotifyingHost (f->convertTo0to1 (control (i).def)); }   // and the start value is no longer rounded either
    }
    store.wake = [this] { triggerAsyncUpdate(); }; store.say = [this] (const Str& s) { say (s); }; store.imported = [this] (int l, std::vector<std::uint64_t> ids) { imported (l, ids); };
    store.renamed = [this] (std::uint64_t from, std::uint64_t to) { rewrite ([=] (State& s) { bool hit = false; for (auto& x : s.sound) if (x == from) { x = to; hit = true; } for (auto& l : s.zone) for (auto& z : l) if (z.sound == from) { z.sound = to; hit = true; } return hit; }); };
    st.set (glob (uSubFilter), 1); st.set (glob (uMonoLow), 1);      // a new sound starts with a clean floor; saved work keeps what it had
    work = std::make_unique<Shop> (*this); readAbout(); push(); startTimerHz (30);
#if CABAL_BENCH
    benchDefaults();
#endif
}
CabalProcessor::~CabalProcessor() { stopTimer(); sk::closeEditorFirst (*this); work = nullptr; store.stop(); cancelPendingUpdate(); }

//============================================================================== controls
void CabalProcessor::put (int c, float v)
{
    const auto& p = control (c); v = juce::jlimit (p.lo, p.hi, std::isfinite (v) ? v : p.def); if (p.step >= 1) v = std::round (v);
    if (c < kNumParams) { if (auto* q = par[(size_t) c]) { if (! applying) { step.touched.set ((size_t) c); step.dirty = true; } q->setValueNotifyingHost (q->convertTo0to1 (v)); } }
    else if (st.get (c) != v) { st.set (c, v); changed(); }
}
void CabalProcessor::begin (int c) { const Lock sl (guard); open(); ++step.held; if (c < kNumParams && par[(size_t) c] != nullptr) { step.touched.set ((size_t) c); par[(size_t) c]->beginChangeGesture(); } }
void CabalProcessor::end (int c) { const Lock sl (guard); step.held = juce::jmax (0, step.held - 1); if (c < kNumParams && par[(size_t) c] != nullptr) par[(size_t) c]->endChangeGesture(); triggerAsyncUpdate(); }
void CabalProcessor::setValue (int c, float v) { const Lock sl (guard); open(); put (c, v); }
void CabalProcessor::changed() { ++stateGen; if (! applying) step.soft = step.dirty = true; noteWaiting(); push(); }
void CabalProcessor::push() { engine().setState (st); syncLayers(); }

// What the engines hold as LayerData, made from the state and the store. A layer whose sound is still being read keeps what it had.
void CabalProcessor::syncLayers()
{
    for (int l = 0; l < kLayers; ++l)
    {
        const auto n = (size_t) l; const int e = (int) std::lround (st.get (layerS (l, sEngine))); auto d = std::make_shared<LayerData>(); bool waitingFor = false, any = false;
        if (e == eCodex) store.table ((int) std::lround (st.get (layerS (l, sOpt))));
        if (cnc::takesSound (e))
        {
            if (e == eWitness && st.nZones[n] > 0) { for (int i = 0; i < juce::jmin ((int) kZones, st.nZones[n]); ++i) { const auto& z = st.zone[n][(size_t) i]; if (auto r = store.get (z.sound, e, l, waitingFor)) d->zones.push_back ({ r, z.keyLo, z.keyHi, z.velLo, z.velHi, z.root, z.robin }); } }
            else d->sound = store.get (st.sound[n], e, l, waitingFor);
            if (waitingFor) continue; if (e == eWitness) { d->slices.assign (st.slice[n].begin(), st.slice[n].begin() + juce::jlimit (0, (int) kSlices, st.nSlices[n])); d->sliceFx.assign (st.sliceFx[n].begin(), st.sliceFx[n].begin() + (std::ptrdiff_t) d->slices.size()); }
        }
        d->curve = st.layerCurve[n]; d->opEnv = st.opEnv[n]; d->drawn = st.drawn[n]; any = d->sound != nullptr || ! d->zones.empty() || ! d->slices.empty() || d->curve.n > 0; for (const auto& c : d->opEnv) any = any || c.n > 0; for (const auto& f : d->drawn) for (float v : f) any = any || v != 0;
        if (! any) d = nullptr; if ((d == nullptr && layerNow[n] == nullptr) || (d != nullptr && layerNow[n] != nullptr && same (*d, *layerNow[n]))) continue;
        layerNow[n] = d; engine().setLayer (l, d);
    }
    bool waitingForSwell = false; const auto sw = st.swellSound != 0 ? store.get (st.swellSound, eWitness, 0, waitingForSwell) : Store::Rec();
    if (! waitingForSwell && sw.get() != swellNow) { swellNow = sw.get(); std::shared_ptr<LayerData> d; if (sw != nullptr) { d = std::make_shared<LayerData>(); d->sound = sw; } engine().setSwell (d); }
}

//============================================================================== undo
bool CabalProcessor::mouseHeld() const { return windowUp.load() && juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown(); }
juce::int64 CabalProcessor::lastPress() const { return windowUp.load() && juce::MessageManager::existsAndIsCurrentThread() ? juce::Desktop::getInstance().getMainMouseSource().getLastMouseDownTime().toMilliseconds() : 0; }
CabalProcessor::Shared CabalProcessor::shot() { if (lastShot == nullptr || lastShotGen != stateGen) { lastShot = std::make_shared<const State> (st); lastShotGen = stateGen; } return lastShot; }

void CabalProcessor::open (bool byController)
{
    if (applying) return; const auto press = lastPress(); if (step.on && ((step.cc && ! byController) || (! byController && press != step.mouse))) close();
    if (! step.on) { step = {}; step.on = true; step.cc = byController; step.ab = ab; step.mouse = press; step.before = values(); step.from = shot(); } step.last = juce::Time::getMillisecondCounter(); triggerAsyncUpdate();
}
void CabalProcessor::close()
{
    if (! step.on) return; Step s; s.name = step.name; s.abFrom = step.ab; s.abTo = ab; s.from = step.from; s.to = step.soft ? shot() : step.from; if (s.to != s.from && text::write (*s.to) == text::write (*s.from)) { bool wait = false; for (size_t i = 0; i < 32; ++i) wait = wait || (waiting[i] != 0 && s.from->learn[i].dest != s.to->learn[i].dest); if (! wait) s.to = s.from; }   // an entry waiting for its controller is not in the text
    for (int i = 0; i < kNumParams; ++i) if (step.touched[(size_t) i]) { const float a = step.before[(size_t) i], b = getParam (i); if (a != b) s.par.push_back ({ (float) i, a, b }); }
    s.when = juce::Time::getMillisecondCounter(); s.quick = windowUp.load() && ! step.cc && (juce::Time::currentTimeMillis() - step.mouse) > 400; const bool nothing = s.par.empty() && s.from == s.to && s.abFrom == s.abTo; step = {}; if (nothing) return;
    fwd.clear(); if (s.quick && s.par.size() == 1 && s.from == s.to && ! back.empty()) { auto& p = back.back(); if (p.quick && p.par.size() == 1 && p.from == p.to && p.par[0][0] == s.par[0][0] && s.when - p.when < 400) { p.par[0][2] = s.par[0][2]; p.when = s.when; return; } }
    back.push_back (std::move (s)); while ((int) back.size() > kSteps) back.pop_front(); tidy();
}
void CabalProcessor::tryClose()
{
    if (! step.on || mouseHeld()) return; if (step.held > 0 && ! windowUp.load()) return;   // with a window and no button down, nothing is held any more (a control may have been rebuilt in the middle of a drag)
    if (step.cc && juce::Time::getMillisecondCounter() - step.last < 500) return; close();
}
void CabalProcessor::settle() { const Lock sl (guard); close(); }

void CabalProcessor::restore (int i, float plain)      // the very same value, not a neighbour: the way to 0..1 and back can be off by one last digit
{
    auto* p = par[(size_t) i]; if (p == nullptr || getParam (i) == plain) return; const float n0 = p->convertTo0to1 (plain); float best = n0, off = 1.0e30f, up = n0, down = n0;
    auto look = [&] (float n) { const float v = p->convertFrom0to1 (p->convertTo0to1 (p->convertFrom0to1 (n))), d = std::abs (v - plain); if (d < off) { off = d; best = n; } };
    look (n0); for (int k = 0; k < 64 && off > 0; ++k) { up = std::nextafter (up, 2.0f); down = std::nextafter (down, -1.0f); if (up <= 1) look (up); if (off > 0 && down >= 0) look (down); }
    p->beginChangeGesture(); p->setValueNotifyingHost (best); p->endChangeGesture();
}
bool CabalProcessor::walk (bool undoing)
{
    const Lock sl (guard); close(); auto &from = undoing ? back : fwd, &to = undoing ? fwd : back; if (from.empty()) return false; Step s = std::move (from.back()); from.pop_back();
    const juce::ScopedValueSetter<bool> sv (applying, true); if (s.abFrom != s.abTo) { other.par = values(); other.st = shot(); ab = undoing ? s.abFrom : s.abTo; }
    for (const auto& p : s.par) restore ((int) p[0], undoing ? p[1] : p[2]); if (s.from != s.to) { st = undoing ? *s.from : *s.to; changed(); lastShot = undoing ? s.from : s.to; lastShotGen = stateGen; }
    to.push_back (std::move (s)); step = {}; ++gen; return true;
}
void CabalProcessor::replaceAll (const Values& v, const State& s) { for (int i = 0; i < kNumParams; ++i) { step.touched.set ((size_t) i); restore (i, v[(size_t) i]); } st = s; changed(); ++gen; }
void CabalProcessor::switchSide()
{
    const Lock sl (guard); close(); open(); Side now { shot(), values() }; if (! otherUsed) { other = now; otherUsed = true; } const Side next = other; other = now; ab = 1 - ab; State s = *next.st; text::keepSetup (st, s); replaceAll (next.par, s); close();
}
void CabalProcessor::copySide() { const Lock sl (guard); close(); other = { shot(), values() }; otherUsed = true; say (Str (ab == 0 ? "A" : "B") + " is copied to " + (ab == 0 ? "B." : "A.")); }

template <class F> void CabalProcessor::rewrite (F&& f)
{
    std::map<const State*, Shared> made; auto one = [&] (Shared& s) { if (s == nullptr) return; auto i = made.find (s.get()); if (i == made.end()) { auto c = std::make_shared<State> (*s); const auto* was = s.get(); i = made.emplace (was, f (*c) ? Shared (c) : s).first; } s = i->second; };
    auto keep = made; std::vector<Shared> hold; for (auto* q : { &back, &fwd }) for (auto& s : *q) { hold.push_back (s.from); hold.push_back (s.to); } hold.push_back (other.st); hold.push_back (step.from);   // so that no address is used twice while this runs
    for (auto* q : { &back, &fwd }) for (auto& s : *q) { one (s.from); one (s.to); } one (other.st); one (step.from); if (f (st)) { ++stateGen; noteWaiting(); engine().setState (st); }
}

//============================================================================== text, project
std::string CabalProcessor::soundText (bool setup) const { const Lock sl (guard); const auto v = values(); return text::write (st, setup, v.data()); }
bool CabalProcessor::setSoundText (const std::string& t)
{
    const Lock sl (guard); auto s = std::make_unique<State>(); Values v = values(); if (! text::read (t, *s, v.data())) { say ("The clipboard holds no Cabal sound."); return false; }
    close(); open(); text::keepSetup (st, *s); replaceAll (v, *s); close(); return true;
}
void CabalProcessor::getStateInformation (juce::MemoryBlock& out)
{
    const Lock sl (guard); Base::getStateInformation (out); auto xml = getXmlFromBinary (out.getData(), (int) out.getSize()); if (xml == nullptr) return;
    auto* e = xml->createNewChildElement (kStateTag); e->setAttribute ("text", words (text::write (st))); e->setAttribute ("side", ab); auto ids = soundsOf (st); front.save (*xml);
    if (otherUsed && other.st != nullptr) { xml->createNewChildElement (kOtherTag)->setAttribute ("text", words (text::write (*other.st, true, other.par.data()))); for (auto id : soundsOf (*other.st)) if (std::find (ids.begin(), ids.end(), id) == ids.end()) ids.push_back (id); }
    if (const auto l = store.save (*xml, ids, st.get (glob (uSaveLink)) > 0.5f, kMaxProject, true); ! l.isEmpty()) say (l.joinIntoString (", ") + (l.size() == 1 ? " is" : " are") + " too long to keep in the project: only the way to the file is saved.");
    out.reset(); copyXmlToBinary (*xml, out);
}
void CabalProcessor::setStateInformation (const void* data, int size)
{
    if (data == nullptr || size <= 0) return; auto xml = getXmlFromBinary (data, size); if (xml == nullptr) return;
    if (xml->hasTagName (CabalTraits::oldName())) { xml->setTagName (apvts.state.getType().toString()); xml->removeAttribute ("linkId"); }      // a project of the other one of the two
    if (! xml->hasTagName (apvts.state.getType())) return; const Lock sl (guard);
    auto s = std::make_unique<State>(), o = std::make_unique<State>(); Values v {}; int side = 0; bool two = false;
    if (auto* e = xml->getChildByName (kStateTag)) { side = e->getIntAttribute ("side") == 1 ? 1 : 0; if (! text::read (e->getStringAttribute ("text").toStdString(), *s)) say ("Part of this project is damaged: only the dials could be read."); }
    if (auto* e = xml->getChildByName (kOtherTag)) two = text::read (e->getStringAttribute ("text").toStdString(), *o, v.data());
    back.clear(); fwd.clear(); step = {}; store.prune ([] (std::uint64_t) { return false; }); store.load (*xml); for (int l = 0; l < kLayers; ++l) store.cancel (l);
    front.load (xml->getChildByName (cnc::impact::kTag));
    for (const char* t : { kStateTag, kOtherTag, "Sound", cnc::impact::kTag }) xml->deleteAllChildElementsWithTagName (t); juce::MemoryBlock rest; copyXmlToBinary (*xml, rest); Base::setStateInformation (rest.getData(), (int) rest.getSize());
    ab = two ? side : 0; otherUsed = two; other = two ? Side { std::make_shared<const State> (*o), v } : Side {}; const juce::ScopedValueSetter<bool> sv (applying, true); st = *s; changed(); step = {}; ++gen; editedIndex = -2; setComposed (apvts.state.getProperty ("composed", "").toString());
}

//============================================================================== presets
namespace
{
    struct Factory      // Plain, then every preset of CabalPresets.h, read once
    {
        std::vector<std::unique_ptr<factory::Preset>> read; std::vector<sk::Preset> list { { "Plain", {} } };
        Factory()
        {
            const int n = factory::count(); read.reserve ((size_t) n); list.reserve ((size_t) n + 1);
            for (int i = 0; i < n; ++i)
            {
                auto p = factory::read (i); jassert (p != nullptr && p->errors.empty());      // tests/presets_test.cpp names what is misspelt
                sk::Preset q { p->name.c_str(), {} }; for (int c = 0; c < kNumParams; ++c) if (p->host[(size_t) c] != CabalTraits::params()[c].def) q.values.push_back ({ c, p->host[(size_t) c] });
                read.push_back (std::move (p)); list.push_back (std::move (q));
            }
        }
        static const Factory& get() { static const Factory f; return f; }
    };
}
const std::vector<sk::Preset>& CabalTraits::presets() { return Factory::get().list; }

const CabalProcessor::About* CabalProcessor::aboutOf (int index) const
{
    static const std::vector<About> made = [] { std::vector<About> o; for (const auto& p : Factory::get().read) { About a; a.name = Str::fromUTF8 (p->name.c_str()); a.description = Str::fromUTF8 (p->about.c_str()); a.tags = words (text::getWords (p->st.tags)); a.type = p->kind; a.text = words (text::write (p->st, false)); o.push_back (std::move (a)); } return o; }();
    if (! isUserPreset (index)) return juce::isPositiveAndBelow (index - 1, (int) made.size()) ? &made[(size_t) index - 1] : nullptr; const auto n = presetName (index); for (const auto& a : about) if (a.name == n) return &a; return nullptr; }
void CabalProcessor::readAbout()       // from the head of each file: the sounds stand behind it
{
    about.clear(); ++aboutGen;
    for (const auto& f : userPresetFolder().findChildFiles (juce::File::findFiles, false, Str ("*") + kExt))
    {
        juce::FileInputStream in (f); if (! in.openedOk()) continue; juce::MemoryBlock mb; in.readIntoMemoryBlock (mb, 2 << 20); const auto t = Str::fromUTF8 ((const char*) mb.getData(), (int) mb.getSize()); const int r = t.indexOf ("<AudioSummonerPreset"); if (r < 0) continue;
        auto root = juce::parseXML (t.substring (r).upToFirstOccurrenceOf (">", true, false).trimCharactersAtEnd ("/>") + "/>"); if (root == nullptr || (root->getStringAttribute ("plugin") != CabalTraits::name() && root->getStringAttribute ("plugin") != CabalTraits::oldName())) continue; About a; a.file = f; a.name = root->getStringAttribute ("name", f.getFileNameWithoutExtension());
        if (const int q = t.indexOf (Str ("<") + kStateTag); q >= 0) if (auto e = juce::parseXML (t.substring (q).upToFirstOccurrenceOf ("/>", true, false))) { a.text = e->getStringAttribute ("text"); a.type = e->getIntAttribute ("type", -1); a.tags = e->getStringAttribute ("tags"); a.author = e->getStringAttribute ("author"); }
        about.push_back (std::move (a));
    }
}
void CabalProcessor::refreshUserPresets() { Base::refreshUserPresets(); readAbout(); }
void CabalProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets())) return; const Lock sl (guard); close(); open(); auto s = std::make_unique<State>();
    if (index > 0) front.setOn (false);      // a preset of the list is a sound of the Workshop (some hosts ask for Plain on their own)
    if (const auto* a = aboutOf (index)) { if (a->text.isNotEmpty() && ! text::read (a->text.toStdString(), *s)) say (a->name + " is damaged: only its dials could be read."); if (isUserPreset (index)) if (auto xml = juce::parseXML (a->file)) store.load (*xml); }
    if (index == 0) { s->set (glob (uSubFilter), 1); s->set (glob (uMonoLow), 1); }
    text::keepSetup (st, *s); step.touched.set(); setComposed ({}); Base::applyPreset (index); st = *s; changed(); ++gen; ++picked; close();
}

//============================================================================== presets of one source or one effect
namespace
{
    const char* const kModuleEffect[kFx] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" };
}
juce::File CabalProcessor::moduleFolder (int engine, int fx)
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Cabal").getChildFile ("Module Presets").getChildFile (fx >= 0 ? kModuleEffect[fx] : kEngineName[juce::jlimit (0, (int) kEngines, engine)]);
}
juce::Array<juce::File> CabalProcessor::moduleFiles (int engine, int fx)
{
    auto a = moduleFolder (engine, fx).findChildFiles (juce::File::findFiles, false, "*.json"); a.sort(); return a;
}
void CabalProcessor::applyModule (int engine, int fx, int index, int layer)
{
    std::string values, curves; modules::Preset m { "", "", "", "" }; Curve<16> amp;
    if (fx >= (int) kFx || (fx < 0 && (! juce::isPositiveAndBelow (engine, (int) kEngines) || ! juce::isPositiveAndBelow (layer, (int) kLayers)))) return;      // an empty layer has no source
    const int factory = fx >= 0 ? modules::kEach : modules::count (engine);
    if (juce::isPositiveAndBelow (index, factory)) m = fx >= 0 ? modules::effect (fx, index) : modules::source (engine, index);
    else
    {
        const auto files = moduleFiles (engine, fx); const int at = index - factory; if (! juce::isPositiveAndBelow (at, files.size())) return;
        const auto v = juce::JSON::parse (files[at]); const auto* o = v.getProperty ("values", {}).getDynamicObject(); if (o == nullptr) { tell (files[at].getFileName() + " is not a preset of this kind."); return; }
        for (const auto& p : o->getProperties()) values += p.name.toString().toStdString() + "=" + p.value.toString().toStdString() + ";";
        if (const auto* ops = v.getProperty ("opEnv", {}).getArray())
        {
            for (int op = 0; op < ops->size(); ++op) { if (op > 0) curves += "|"; if (const auto* pts = ops->getReference (op).getArray()) for (const auto& q : *pts) if (const auto* xyz = q.getArray(); xyz != nullptr && xyz->size() == 3) curves += (xyz->getReference (0).toString() + " " + xyz->getReference (1).toString() + " " + xyz->getReference (2).toString() + ",").toStdString(); }
        }
        modules::points (v.getProperty ("ampCurve", "").toString().toStdString(), amp); m.values = values.c_str(); m.curves = curves.c_str();
    }
    const Lock sl (guard); close(); open();
    if (fx >= 0) for (int k = 0; k < kFxMore[fx]; ++k) { const int c = fxM (fx, k); step.touched.set ((size_t) c); step.dirty = true; restore (c, control (c).def); }      // a preset that does not name a later dial means its default
    modules::values (m, juce::jmax (0, layer), [this] (int c, float v)
    {
        v = text::cleanValue (c, v); if (c < kNumParams) { step.touched.set ((size_t) c); step.dirty = true; restore (c, v); } else st.set (c, v);
    });
    if (fx < 0) { modules::curves (m, layer, st); st.layerCurve[(size_t) layer] = amp; }      // the drawn amp curve: none in the factory's
    changed(); ++gen; close();
}
juce::File CabalProcessor::modPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Cabal").getChildFile ("Module Presets").getChildFile ("Modulation");
}
juce::Array<juce::File> CabalProcessor::modPresetFiles()
{
    auto a = modPresetFolder().findChildFiles (juce::File::findFiles, false, "*.json"); a.sort(); return a;
}
void CabalProcessor::applyModPreset (int index)
{
    modpresets::Saved own; modpresets::Preset m { "", "None", "", "", "", "", "" };
    if (juce::isPositiveAndBelow (index, modpresets::kFactoryCount)) m = modpresets::kFactory[index];
    else if (index >= 0)
    {
        const auto files = modPresetFiles(); const int at = index - modpresets::kFactoryCount; if (! juce::isPositiveAndBelow (at, files.size())) return;
        const auto v = juce::JSON::parse (files[at]); if (! v.hasProperty ("rows")) { tell (files[at].getFileName() + " is not a modulation preset."); return; }
        own = { v.getProperty ("values", "").toString().toStdString(), v.getProperty ("rows", "").toString().toStdString(), v.getProperty ("steps", "").toString().toStdString(), v.getProperty ("curves", "").toString().toStdString() };
        m = own.preset ("", "");
    }
    const Lock sl (guard); close(); open();
    const auto res = modpresets::apply (m, st, [this] (int c, float v)
    {
        v = text::cleanValue (c, v); if (c < kNumParams) { step.touched.set ((size_t) c); step.dirty = true; restore (c, v); } else st.set (c, v);
    });
    if (res.dropped > 0) say (juce::String (res.dropped) + " rows did not fit: all 64 matrix rows are in use.");
    changed(); ++gen; close();
}
bool CabalProcessor::saveModPreset (const juce::String& name)
{
    const Lock sl (guard); const auto clean = name.trim(); const auto file = modPresetFile (clean); if (file == juce::File()) return false;
    const auto o = modpresets::capture (st, [this] (int c) { return value (c); });
    auto* j = new juce::DynamicObject(); j->setProperty ("name", clean); j->setProperty ("about", ""); j->setProperty ("values", juce::String (o.values)); j->setProperty ("rows", juce::String (o.rows)); j->setProperty ("steps", juce::String (o.steps)); j->setProperty ("curves", juce::String (o.curves));
    modPresetFolder().createDirectory(); return file.replaceWithText (juce::JSON::toString (juce::var (j)), false, false, "\n");
}
juce::File CabalProcessor::modPresetFile (const juce::String& name)
{
    const auto legal = juce::File::createLegalFileName (name.trim()); return legal.isEmpty() ? juce::File() : modPresetFolder().getChildFile (legal + ".json");
}
bool CabalProcessor::renameModPreset (const juce::File& from, const juce::String& name)
{
    const auto to = modPresetFile (name); if (to == juce::File() || ! from.existsAsFile() || (to != from && to.existsAsFile())) return false;
    auto v = juce::JSON::parse (from); auto* j = v.getDynamicObject(); if (j == nullptr) return false; j->setProperty ("name", name.trim());
    const auto spare = from.getSiblingFile (from.getFileName() + ".new");                        // written whole before the old one goes; also when only the capitals change
    if (! spare.replaceWithText (juce::JSON::toString (v), false, false, "\n")) return false;
    if (! from.deleteFile()) { spare.deleteFile(); return false; }
    return spare.moveFileTo (to);
}
bool CabalProcessor::deleteModPreset (const juce::File& file) { return file.existsAsFile() && file.moveToTrash(); }
bool CabalProcessor::saveModule (const juce::String& name, int layer, int fx)
{
    const Lock sl (guard); const auto clean = name.trim(); const auto legal = juce::File::createLegalFileName (clean); if (legal.isEmpty() || fx >= (int) kFx || (fx < 0 && ! juce::isPositiveAndBelow (layer, (int) kLayers))) return false;
    const int engine = fx >= 0 ? 0 : (int) std::lround (st.get (layerS (layer, sEngine))); if (fx < 0 && ! juce::isPositiveAndBelow (engine, (int) kEngines)) return false;
    auto* values = new juce::DynamicObject(); std::string_view keys ((fx >= 0 ? modules::effect (fx, 0) : modules::source (engine, 0)).values);      // the factory preset names the controls that belong to it
    while (! keys.empty())
    {
        const auto end = keys.find (';'); const auto item = keys.substr (0, end); keys.remove_prefix (end == std::string_view::npos ? keys.size() : end + 1);
        const auto eq = item.find ('='); if (eq == std::string_view::npos) continue; const std::string key (item.substr (0, eq)); auto id = key; if (const auto n = id.find ("{n}"); n != std::string::npos) id.replace (n, 3, std::to_string (layer + 1));
        const auto found = text::ids().find (id); if (found == text::ids().end()) continue; const int c = found->second; const float v = value (c);
        if (fx < 0 && c == layerS (layer, sEngine)) values->setProperty (juce::Identifier (juce::String (key)), juce::String (kEngineName[engine])); else values->setProperty (juce::Identifier (juce::String (key)), (double) v);
    }
    if (fx >= 0) for (int k = 0; k < kFxMore[fx]; ++k) { const int c = fxM (fx, k); values->setProperty (juce::Identifier (juce::String (control (c).id)), (double) value (c)); }
    auto* o = new juce::DynamicObject(); o->setProperty ("name", clean); o->setProperty ("about", ""); o->setProperty ("values", juce::var (values));
    if (fx < 0 && engine == eFlame)
    {
        juce::Array<juce::var> ops; for (const auto& curve : st.opEnv[(size_t) layer]) { juce::Array<juce::var> pts; for (int i = 0; i < curve.n; ++i) pts.add (juce::var (juce::Array<juce::var> { curve.p[(size_t) i].x, curve.p[(size_t) i].y, curve.p[(size_t) i].bend })); ops.add (juce::var (pts)); }
        o->setProperty ("opEnv", ops);
    }
    if (fx < 0) if (const auto& curve = st.layerCurve[(size_t) layer]; curve.n > 0)
    {
        std::string text; for (int i = 0; i < curve.n; ++i) { const auto& q = curve.p[(size_t) i]; text += (i > 0 ? "," : "") + text::writeNumber (q.x) + " " + text::writeNumber (q.y) + " " + text::writeNumber (q.bend); }
        o->setProperty ("ampCurve", words (text));
    }
    const auto folder = moduleFolder (engine, fx); folder.createDirectory(); const bool ok = folder.getChildFile (legal + ".json").replaceWithText (juce::JSON::toString (juce::var (o)), false, false, "\n");
    tell (ok ? clean + " is saved in " + folder.getFullPathName() + "." : "Could not write to " + folder.getFullPathName() + "."); return ok;
}

//============================================================================== the composer
void CabalProcessor::setComposed (const Str& name)
{
    { const Lock sl (guard); composed = name; hasComposed.store (name.isNotEmpty()); }
    composedText.clear(); composedGen = -1; composedEdited = false;
    if (name.isEmpty()) apvts.state.removeProperty ("composed", nullptr); else apvts.state.setProperty ("composed", name, nullptr);
}
juce::String CabalProcessor::presetName (int index) const
{
    if (index == 0 && isComposed()) { const Lock sl (guard); return composed; }
    return Base::presetName (index);
}
bool CabalProcessor::applyComposed()
{
    const compose::Spec spec { juce::jlimit (0, compose::kActions - 1, composeAction), juce::jlimit (0, compose::kMaterials - 1, composeMaterial), juce::jlimit (0, compose::kSizes - 1, composeSize), composeSeed };
    const auto made = compose::make (spec);
    if (made == nullptr || ! made->errors.empty()) { tell (made == nullptr || made->errors.empty() ? Str ("This could not be composed.") : "This could not be composed: " + words (made->errors.front())); return false; }
    const Lock sl (guard); close(); open(); auto s = std::make_unique<State>(); text::read (text::write (made->st, false), *s); text::keepSetup (st, *s);      // the same road a factory preset takes
    step.touched.set(); Base::applyPreset (0);
    for (int i = 0; i < kNumParams; ++i) if (! sk::presetKeeps<CabalTraits> (i)) restore (i, text::cleanValue (i, made->host[(size_t) i]));
    st = *s; changed(); ++gen; step.name = "Compose"; close();
    const auto name = words (made->name); setComposed (name.isEmpty() ? Str ("Composed") : name); return true;
}
bool CabalProcessor::dice (std::uint32_t parts, float reach, std::uint32_t seed)
{
    const Lock sl (guard); if (parts == 0) return false; auto s = std::make_unique<cnc::vary::Sound> (heard()); const auto locks = st.lockGroups;
    s->st.lockGroups = locks | ~parts; cnc::vary::roll (*s, seed, reach); s->st.lockGroups = locks;
    close(); open(); Values v {}; for (int i = 0; i < cnc::kNumParams; ++i) { v[(size_t) i] = s->host[(size_t) i]; step.touched.set ((size_t) i); } replaceAll (v, s->st); step.name = "Dice"; close(); return true;
}
bool CabalProcessor::saveUserPreset (const Str& name)
{
    const Lock sl (guard); const auto clean = name.trim(); const auto file = userPresetFolder().getChildFile (juce::File::createLegalFileName (clean) + kExt); if (clean.isEmpty()) return false;
    for (const auto& a : about) if (a.file == file && a.name != clean) { say ("The name is too close to \"" + a.name + "\", which has the same file name."); return false; }
    close(); if (! Base::saveUserPreset (clean)) return false; setComposed ({}); auto xml = juce::parseXML (file); if (xml == nullptr) return false;
    auto* e = new juce::XmlElement (kStateTag); e->setAttribute ("type", (int) st.presetType); e->setAttribute ("tags", words (text::getWords (st.tags))); e->setAttribute ("author", words (text::getWords (st.author))); e->setAttribute ("text", words (text::write (st, false))); xml->prependChildElement (e);
    const auto l = store.save (*xml, soundsOf (st), st.get (glob (uSaveLink)) > 0.5f, kMaxPreset, false); if (! xml->writeTo (file)) return false; if (! l.isEmpty()) say (clean + " is saved. " + l.joinIntoString (", ") + (l.size() == 1 ? " is" : " are") + " too long to keep in it: only the way to the file is saved.");
    refreshUserPresets(); return true;
}
bool CabalProcessor::deleteUserPreset (int index) { const Lock sl (guard); return Base::deleteUserPreset (index); }
bool CabalProcessor::renameUserPreset (int index, const Str& name)
{
    const Lock sl (guard); const auto* a = aboutOf (index); const auto clean = name.trim(); const auto legal = juce::File::createLegalFileName (clean); if (a == nullptr || ! isUserPreset (index) || clean.isEmpty() || legal.isEmpty()) return false; if (clean == a->name) return true;
    const auto old = a->file, to = userPresetFolder().getChildFile (legal + kExt); if (userPresetExists (clean) || (to.existsAsFile() && to != old)) { say ("There is already a preset called " + clean + "."); return false; }
    auto xml = juce::parseXML (old); if (xml == nullptr) return false; const bool now = getPresetIndex() == index; xml->setAttribute ("name", clean); if (now && ! Base::saveUserPreset (clean)) return false;   // the kit's own way to call another preset the present one; the file is written over at once
    if (! xml->writeTo (to)) return false; if (to != old) old.deleteFile(); refreshUserPresets(); return true;
}
bool CabalProcessor::presetIsEdited() const
{
    if (isComposed())      // against the sound as it was composed
    {
        const auto v = values(); if (composedGen == stateGen && v == composedValues) return composedEdited;
        const Lock sl (guard); const auto t = text::write (st, false, v.data()); if (composedText.empty()) composedText = t;
        composedValues = v; composedGen = stateGen; return composedEdited = t != composedText;
    }
    if (Base::presetIsEdited()) return true; const int i = getPresetIndex(); const bool other_ = i != editedIndex || editedAbout != aboutGen; if (! other_ && editedGen == stateGen) return edited; const Lock sl (guard);
    if (other_) { State s; if (const auto* a = aboutOf (i)) text::read (a->text.toStdString(), s); if (i == 0) { s.set (glob (uSubFilter), 1); s.set (glob (uMonoLow), 1); } editedText = text::write (s, false); editedIndex = i; editedAbout = aboutGen; } editedGen = stateGen; return edited = text::write (st, false) != editedText;
}

//============================================================================== sounds
std::vector<std::uint64_t> CabalProcessor::soundsOf (const State& s) const { std::vector<std::uint64_t> o; auto add = [&o] (std::uint64_t id) { if (id != 0 && std::find (o.begin(), o.end(), id) == o.end()) o.push_back (id); }; for (size_t l = 0; l < kLayers; ++l) { add (s.sound[l]); for (int i = 0; i < juce::jlimit (0, (int) kZones, s.nZones[l]); ++i) add (s.zone[l][(size_t) i].sound); } add (s.swellSound); return o; }
void CabalProcessor::tidy()            // sounds nothing remembers any more
{
    std::vector<std::uint64_t> all; std::vector<const State*> seen; auto add = [&] (const State* s) { if (s == nullptr || std::find (seen.begin(), seen.end(), s) != seen.end()) return; seen.push_back (s); for (auto id : soundsOf (*s)) all.push_back (id); };
    add (&st); add (other.st.get()); add (step.from.get()); for (const auto& s : lent) add (s.get()); for (const auto& s : past) add (s.second.get()); for (auto* q : { &back, &fwd }) for (auto& s : *q) { add (s.from.get()); add (s.to.get()); } store.prune ([&all] (std::uint64_t id) { return std::find (all.begin(), all.end(), id) != all.end(); });
}
void CabalProcessor::importSounds (const juce::StringArray& paths, int l)
{
    const Lock sl (guard); if (! juce::isPositiveAndBelow (l, (int) kLayers)) return; const int e = (int) std::lround (st.get (layerS (l, sEngine))); if (! cnc::takesSound (e)) { say ("Drop a sound on a layer that plays one: Relic, Dust, Witness or Codex."); return; }
    juce::StringArray good; for (const auto& p : paths) if (store.reads (p)) good.add (p); if (good.isEmpty()) { say ("This is not a sound the plugin can read."); return; } if (e != eWitness) good.removeRange (1, good.size()); else good.removeRange (kZones, good.size()); store.import (good, l, e);
}
void CabalProcessor::imported (int l, const std::vector<std::uint64_t>& ids)
{
    tryClose(); const auto n = (size_t) l; const int e = (int) std::lround (st.get (layerS (l, sEngine)));
    edit ([&] (State& s) { s.nZones[n] = 0; s.zone[n].fill ({}); s.nSlices[n] = 0; s.slice[n].fill (0); s.sliceFx[n].fill ({}); s.sound[n] = ids[0]; if (e == eCodex) s.set (layerS (l, sOpt), (float) SpiritCodex::kFromSound);
        if (e == eWitness && ids.size() > 1) { s.sound[n] = 0; for (size_t i = 0; i < ids.size() && i < kZones; ++i) { auto& z = s.zone[n][i]; z.sound = ids[i]; z.keyLo = z.keyHi = z.root = (std::uint8_t) (36 + i); s.nZones[n] = (int) i + 1; } if (s.get (layerS (l, sOpt)) == 1) s.set (layerS (l, sOpt), 0); } });
    if (message.isEmpty()) say (ids.size() > 1 ? Str ((int) ids.size()) + " sounds are on layer " + Str (l + 1) + ", a key each from 36 up." : soundName (l) + " is on layer " + Str (l + 1) + "."); ++gen;
}
void CabalProcessor::cancelImport (int l) { const Lock sl (guard); store.cancel (l); }
void CabalProcessor::clearSound (int l) { edit ([l] (State& s) { const auto n = (size_t) l; s.sound[n] = 0; s.nZones[n] = 0; s.zone[n].fill ({}); s.nSlices[n] = 0; s.slice[n].fill (0); s.sliceFx[n].fill ({}); if (s.get (layerS (l, sEngine)) == (float) eCodex && s.get (layerS (l, sOpt)) == (float) SpiritCodex::kFromSound) s.set (layerS (l, sOpt), 0); }); }
juce::String CabalProcessor::soundName (int l) const { const Lock sl (guard); if (st.nZones[(size_t) l] > 0) return Str (st.nZones[(size_t) l]) + " sounds"; const auto id = st.sound[(size_t) l]; if (id == 0) return {}; const auto* e = store.find (id); return e != nullptr && e->name.isNotEmpty() ? e->name : Str ("a sound"); }
juce::String CabalProcessor::soundTrouble (int l) const { const Lock sl (guard); if (! cnc::takesSound ((int) std::lround (st.get (layerS (l, sEngine))))) return {}; const int z = st.nZones[(size_t) l]; for (int i = 0; i < juce::jmax (1, z); ++i) if (const auto* e = store.find (z > 0 ? st.zone[(size_t) l][(size_t) i].sound : st.sound[(size_t) l]); e != nullptr && e->lost) return e->why; return {}; }
std::shared_ptr<const Recording> CabalProcessor::sound (int l) const { const Lock sl (guard); const auto* e = store.find (st.sound[(size_t) l]); return e != nullptr ? e->rec : nullptr; }

static void setSlices (State& s, int l, std::vector<float> v) { std::sort (v.begin(), v.end()); if (v.size() > kSlices) v.resize (kSlices);
    {   // a slice that stays where it was keeps its setting
        const auto was = s.sliceFx[(size_t) l]; const auto at = s.slice[(size_t) l]; const int n = s.nSlices[(size_t) l]; s.sliceFx[(size_t) l].fill ({});
        for (size_t i = 0; i < v.size(); ++i) for (int k = 0; k < n; ++k) if (std::abs (at[(size_t) k] - v[i]) < 1.0e-4f) { s.sliceFx[(size_t) l][i] = was[(size_t) k]; break; }
    }
    s.slice[(size_t) l].fill (0); std::copy (v.begin(), v.end(), s.slice[(size_t) l].begin()); s.nSlices[(size_t) l] = (int) v.size(); if (s.get (layerS (l, sEngine)) == (float) eWitness) s.set (layerS (l, sOpt), 1); }
void CabalProcessor::sliceHits (int l) { if (auto r = sound (l)) { auto v = findHits (*r); say (Str ((int) v.size()) + (v.size() == 1 ? " slice." : " slices, played from key 36 up.")); edit ([&] (State& s) { setSlices (s, l, v); }); } else say ("There is no sound to slice yet."); }
void CabalProcessor::sliceEqual (int l, int n) { n = juce::jlimit (1, (int) kSlices, n); std::vector<float> v; for (int i = 0; i < n; ++i) v.push_back ((float) i / (float) n); edit ([&] (State& s) { setSlices (s, l, v); }); }
void CabalProcessor::clearSlices (int l) { edit ([l] (State& s) { s.slice[(size_t) l].fill (0); s.nSlices[(size_t) l] = 0; s.sliceFx[(size_t) l].fill ({}); }); }
void CabalProcessor::toggleSlice (int l, float at)
{
    edit ([&] (State& s) { const int n = s.nSlices[(size_t) l]; std::vector<float> v (s.slice[(size_t) l].begin(), s.slice[(size_t) l].begin() + n); if (v.empty()) v.push_back (0); int near = -1; for (int i = 0; i < (int) v.size(); ++i) if (std::abs (v[(size_t) i] - at) < 0.01f) near = i;
        if (near >= 0) v.erase (v.begin() + near); else if (v.size() < kSlices) v.push_back (juce::jlimit (0.0f, 1.0f, at)); setSlices (s, l, v); });
}
void CabalProcessor::moveSlice (int l, int i, float at) { edit ([&] (State& s) { const int n = s.nSlices[(size_t) l]; if (! juce::isPositiveAndBelow (i, n)) return; auto& v = s.slice[(size_t) l]; v[(size_t) i] = juce::jlimit (i > 0 ? v[(size_t) i - 1] : 0.0f, i + 1 < n ? v[(size_t) i + 1] : 1.0f, at); }); }

void CabalProcessor::slicesToLayers (int l)
{
    const Lock sl (guard); if (st.sound[(size_t) l] == 0) { say ("There is no sound to slice yet."); return; } auto s = heard(); const int n = vary::slicesToLayers (s, l), all = st.nSlices[(size_t) l] > 0 ? st.nSlices[(size_t) l] : 16; applySound (s); say (Str (n) + (n == 1 ? " slice plays" : " slices play") + " on layers of their own" + (n < all ? ": there were no more empty layers." : "."));
}
void CabalProcessor::slicesOverKeys (int l) { if (st.nSlices[(size_t) l] == 0) sliceEqual (l, 16); else edit ([l] (State& s) { s.set (layerS (l, sOpt), 1); }); tell (Str (st.nSlices[(size_t) l]) + " slices, a key each from C2 up."); }

//============================================================================== one sound into many
std::shared_ptr<const vary::Lib> CabalProcessor::libOf (const State& s, bool& waiting)
{
    auto o = std::make_shared<vary::Lib>(); for (int l = 0; l < kLayers; ++l) { const int e = (int) std::lround (s.get (layerS (l, sEngine))); if (! cnc::takesSound (e)) continue; auto add = [&] (std::uint64_t id) { if (id != 0) if (auto r = store.get (id, e, l, waiting)) (*o)[{ id, e }] = r; }; add (s.sound[(size_t) l]); if (e == eWitness) for (int i = 0; i < juce::jlimit (0, (int) kZones, s.nZones[(size_t) l]); ++i) add (s.zone[(size_t) l][(size_t) i].sound); } if (s.swellSound != 0) if (auto r = store.get (s.swellSound, eWitness, 0, waiting)) (*o)[{ s.swellSound, eWitness }] = r; return o;
}
vary::Sound CabalProcessor::heard() const { const Lock sl (guard); vary::Sound s; s.host = values(); s.st = st; bool w = false; s.lib = const_cast<CabalProcessor*> (this)->libOf (st, w); return s; }
void CabalProcessor::applySound (const vary::Sound& x) { const Lock sl (guard); close(); open(); auto s = std::make_unique<State> (x.st); text::keepSetup (st, *s); text::clean (*s); replaceAll (x.host, *s); close(); }
void CabalProcessor::applySwell (const vary::Sound& x, Store::Rec r, Store::Block flac) { const Lock sl (guard); store.adopt (std::move (r), std::move (flac), eWitness); applySound (x); }
bool CabalProcessor::presetSound (int index, vary::Sound& o, bool& waiting, int use)
{
    auto& lend = lent[(size_t) use]; int& whose = lentFor[(size_t) use];
    const bool waiting_ = std::exchange (waiting, false); if (! juce::isPositiveAndBelow (index, numPresets())) return false; const Lock sl (guard); if (waiting_ && whose == index && lend != nullptr) { o.st = *lend; o.lib = libOf (o.st, waiting); return true; }      // asked again: the dials are in o already
    o = vary::plain(); lend = nullptr; whose = -1; const auto* a = aboutOf (index); if (! isUserPreset (index)) { const auto v = sk::presetValues (CabalTraits::presets()[(size_t) index], CabalTraits::params(), kNumParams); for (int i = 0; i < kNumParams; ++i) o.host[(size_t) i] = v[(size_t) i]; if (a != nullptr) text::read (a->text.toStdString(), o.st); if (index == 0) { o.st.set (glob (uSubFilter), 1); o.st.set (glob (uMonoLow), 1); } return true; }
    if (a == nullptr) return false;
    auto xml = juce::parseXML (a->file); if (xml == nullptr) return false; for (auto* e : xml->getChildWithTagNameIterator ("Param")) if (auto i = text::ids().find (e->getStringAttribute ("id").toStdString()); i != text::ids().end() && i->second < kNumParams) o.host[(size_t) i->second] = text::cleanValue (i->second, (float) e->getDoubleAttribute ("value"));
    if (a->text.isNotEmpty()) text::read (a->text.toStdString(), o.st); store.load (*xml); lend = std::make_shared<const State> (o.st); whose = index; o.lib = libOf (o.st, waiting); return true;
}
void CabalProcessor::remember()        // twice a second at most, and only when something was changed
{
    const auto t = juce::Time::getMillisecondCounter(); if (step.held > 0 || (! past.empty() && t - pastAt < 500)) return; const auto now = capture.now(); while (past.size() > 1 && past[1].first < capture.start()) past.pop_front(); if (past.size() > 120) past.erase (past.begin() + 1); const auto s = shot(); if (! past.empty() && past.back().second == s) return; past.push_back ({ now, s }); pastAt = t;
}
std::vector<std::pair<std::int64_t, vary::Sound>> CabalProcessor::soundsBetween (std::int64_t from, std::int64_t to)
{
    const Lock sl (guard); std::vector<std::pair<std::int64_t, vary::Sound>> o; bool w = false; for (const auto& q : past) { if (q.first >= to) break; vary::Sound s; s.st = *q.second; s.lib = libOf (s.st, w); if (q.first <= from) o.clear(); o.push_back ({ q.first, std::move (s) }); } return o;
}

//============================================================================== MIDI learn
void CabalProcessor::noteWaiting() { bool any = false; for (size_t i = 0; i < 32; ++i) { const auto& e = st.learn[i]; any = any || e.dest >= 0; if (e.dest < 0 || e.cc >= 0) waiting[i] = 0; else if (waiting[i] == 0) waiting[i] = ++waitCount; } learning.store (any); }
void CabalProcessor::controller (const Cc& m, bool offline)
{
    int first = -1; for (int i = 0; i < 32; ++i) if (waiting[(size_t) i] != 0 && (first < 0 || waiting[(size_t) i] < waiting[(size_t) first])) first = i;
    if (first >= 0)       // written into the step that asked for it, so that learning is one step
    {
        const int dest = st.learn[(size_t) first].dest; rewrite ([&] (State& s) { auto& e = s.learn[(size_t) first]; if (e.dest != dest || e.cc >= 0) return false; e.cc = m.cc; e.channel = m.channel; return true; });
        if (juce::isPositiveAndBelow (dest, kNumControls)) say (Str (control (dest).name) + " now follows controller " + Str ((int) m.cc) + " on channel " + Str ((int) m.channel) + "."); return;
    }
    for (const auto e : st.learn)
    {
        if (e.cc != m.cc || (e.channel != 0 && e.channel != m.channel) || ! juce::isPositiveAndBelow (e.dest, kNumControls)) continue; const auto& p = control (e.dest); const float n = juce::jlimit (0.0f, 1.0f, e.lo + (e.hi - e.lo) * (float) m.value / 127.0f); auto* q = e.dest < kNumParams ? par[(size_t) e.dest] : nullptr;
        const float v = q != nullptr ? q->convertFrom0to1 (n) : warp (n, p.lo, p.hi, p.skewCentre); if (offline) { const juce::ScopedValueSetter<bool> sv (applying, true); put (e.dest, v); continue; }
        open (true); if (q != nullptr) q->beginChangeGesture(); put (e.dest, v); if (q != nullptr) q->endChangeGesture();
    }
}
void CabalProcessor::drainControllers (bool offline)
{
    const int n = ccQueue.getNumReady(); if (n <= 0) return; std::vector<Cc> all; all.reserve ((size_t) n); ccQueue.read (n).forEach ([&] (int i) { all.push_back (ccMem[(size_t) i]); });
    bool wait = false; for (auto w : waiting) wait = wait || w != 0; if (! wait) { std::bitset<2048> seen; std::vector<Cc> last; for (auto i = all.rbegin(); i != all.rend(); ++i) { const auto k = (size_t) (i->cc + 128 * (i->channel - 1)); if (! seen[k]) { seen.set (k); last.push_back (*i); } } std::reverse (last.begin(), last.end()); all.swap (last); }   // only where each one ended up
    for (const auto& c : all) controller (c, offline);
}

//============================================================================== the host
void CabalProcessor::service()
{
    { const Lock sl (guard); if (! isNonRealtime()) drainControllers (false); if (store.pump()) syncLayers(); tryClose(); if (++ticks % 6 == 0) { engine().service(); store.tables(); remember(); } } if (work != nullptr && juce::MessageManager::existsAndIsCurrentThread()) work->pump();
    if (engine().needsPrepare() && getSampleRate() > 0 && ! isNonRealtime()) { suspendProcessing (true); prepareToPlay (getSampleRate(), getBlockSize()); suspendProcessing (false); }   // the audio lock first, then ours, as in a render
}
void CabalProcessor::timerCallback() { service(); }
void CabalProcessor::prepareToPlay (double sr, int block) { const Lock sl (guard); Base::prepareToPlay (sr, block); monSr = (float) sr; monZ = {};
#if CABAL_FX
    if (sr != tapeSr) { tapeSr = sr; for (auto& t : tape) t.assign ((size_t) (kTapeSeconds * sr), 0.0f); tapeAt = 0; takeFrom = -1; }
#endif
    capture.prepare (sr); engine().service(); front.prepare (sr); }
void CabalProcessor::setNonRealtime (bool b) noexcept { Base::setNonRealtime (b); engine().setOffline (b); }
void CabalProcessor::playGesture (bool on) { capture.mark (on); playOn (engine(), on, 0); }
float CabalProcessor::gestureProgress() const { return const_cast<CabalProcessor*> (this)->engine().gestureProgress(); }
bool CabalProcessor::gestureReady() const { return canPlay<Dsp> (0); }
bool CabalProcessor::gestureRunning() const { return const_cast<CabalProcessor*> (this)->engine().gestureRunning(); }

// Monitor only: the sound as it would reach a player through a wall, in mono or from a small speaker. Never on a render (processBlock skips it then).
void CabalProcessor::monitor (juce::AudioBuffer<float>& b)
{
    const bool wall = behindWall.load(), mono = inMono.load(), small = smallSpeaker.load(); if (! (wall || mono || small)) { monZ = {}; return; }
    const int n = b.getNumSamples(), nc = juce::jmin (8, b.getNumChannels()); if (n == 0 || nc == 0) return;
    if ((mono || small) && nc > 1) for (int i = 0; i < n; ++i)      // one speaker: every channel but the LFE folded into left and right alike
    {
        float x = 0; for (int c = 0; c < nc; ++c) { if (nc > 3 && c == 3) continue; x += b.getSample (c, i); } x *= nc > 2 ? 0.5f : 1.0f / (float) nc;
        for (int c = 0; c < nc; ++c) b.setSample (c, i, c < 2 ? x : 0.0f);
    }
    const float wallK = 1 - std::exp (-6.2831853f * 650.0f / monSr), lowK = 1 - std::exp (-6.2831853f * 320.0f / monSr), highK = 1 - std::exp (-6.2831853f * 6500.0f / monSr);
    for (int c = 0; c < nc; ++c)
    {
        auto* d = b.getWritePointer (c); auto& z = monZ[(size_t) c];
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            if (small) { z[0] += lowK * (x - z[0]); x -= z[0]; z[1] += lowK * (x - z[1]); x -= z[1]; z[2] += highK * (x - z[2]); z[3] += highK * (z[2] - z[3]); x = z[3]; }
            if (wall) { z[4] += wallK * (x - z[4]); z[5] += wallK * (z[4] - z[5]); z[6] += wallK * (z[5] - z[6]); x = z[6] * 0.7f; }
            d[i] = x;
        }
    }
}

void CabalProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)
{
    const juce::ScopedNoDenormals quietly;      // the kit's own ends with its processBlock: what is added after it needs one too
    double ppq = 0; bool playing = false; if (auto* h = getPlayHead()) if (auto pos = h->getPosition()) { if (auto t = pos->getBpm()) bpm.store (*t); if (auto q = pos->getPpqPosition()) ppq = *q; playing = pos->getIsPlaying(); }
    keys.processNextMidiBuffer (m, 0, b.getNumSamples(), true);
    if (learning.load()) for (const auto e : m) if (e.numBytes == 3 && (e.data[0] & 0xf0) == 0xb0 && e.data[1] < 120) ccQueue.write (1).forEach ([&] (int i) { ccMem[(size_t) i] = { e.data[1], (std::uint8_t) ((e.data[0] & 15) + 1), e.data[2] }; });
    if (front.on() && ! kFxBuild)      // Impact: the hit and nothing else
    {
        if (isNonRealtime()) front.wait();
        b.clear(); front.process (b, m, getSampleRate()); if (! isNonRealtime()) monitor (b); wasFront = true; return;
    }
    if (std::exchange (wasFront, false)) for (int ch = 1; ch <= 16; ++ch) m.addEvent (juce::MidiMessage::allSoundOff (ch), 0);      // back from Impact: a key let go while it was up never reached the Workshop
    if (isNonRealtime())   // a render may wait: for sounds still being read, and so that a learned controller moves its control in the block it comes in
    {
        const auto start = juce::Time::getMillisecondCounter(); bool taken = false;
        for (;;)
        {
            if (guard.tryEnter()) { drainControllers (true); if (store.pump()) syncLayers(); guard.exit(); taken = true; } const auto spent = juce::Time::getMillisecondCounter() - start; const bool busy = store.busy(); if (! busy) gaveUp = false;
            if ((taken && (! busy || gaveUp)) || (! busy && spent > 500)) break; if (spent > 60000) { gaveUp = true; break; } juce::Thread::sleep (2);
        }
    }
    if (! isNonRealtime()) capture.block (m, b.getNumSamples(), [this] (int i) { return getParam (i); }, bpm.load(), ppq, playing);
#if CABAL_FX
    if (const int in = getMainBusNumInputChannels(), n = b.getNumSamples(); in > 0 && ! tape[0].empty())
    {
        const auto size = (std::int64_t) tape[0].size(); auto at = tapeAt.load (std::memory_order_relaxed); const float* l = b.getReadPointer (0); const float* r = b.getReadPointer (in > 1 && b.getNumChannels() > 1 ? 1 : 0);
        for (int i = 0; i < n; ++i, ++at) { const auto k = (size_t) (at % size); tape[0][k] = std::isfinite (l[i]) ? l[i] : 0.0f; tape[1][k] = std::isfinite (r[i]) ? r[i] : 0.0f; } tapeAt.store (at, std::memory_order_release);
    }
#endif
    Base::processBlock (b, m);
    if (! isNonRealtime()) { capture.level (b.getMagnitude (0, b.getNumSamples())); work->mix (b, getSampleRate()); monitor (b); }
}

juce::File CabalProcessor::userPresetFolder() const { return Base::userPresetFolder().getSiblingFile ("Cabal"); }

#if CABAL_FX
void CabalProcessor::copyTape (float* peaks, int n, double seconds) const
{
    std::fill (peaks, peaks + n, 0.0f); const auto size = (std::int64_t) tape[0].size(), end = tapeAt.load (std::memory_order_acquire), len = (std::int64_t) (seconds * tapeSr); if (size == 0 || len < n) return;
    const auto step = juce::jmax ((std::int64_t) 1, len / n / 64); for (int i = 0; i < n; ++i) for (auto t = end - len + len * i / n; t < end - len + len * (i + 1) / n; t += step) if (t >= 0) peaks[i] = juce::jmax (peaks[i], std::abs (tape[0][(size_t) (t % size)]), std::abs (tape[1][(size_t) (t % size)]));
}
// The stretch from here to now becomes a file of its own in Documents, Cabal, Takes, so that a project that keeps only the way to its sounds finds it again, and goes the way every sound goes
bool CabalProcessor::keepInput (std::int64_t from, int layer)
{
    const auto size = (std::int64_t) tape[0].size(), end = tapeAt.load (std::memory_order_acquire); from = juce::jmax (from, (std::int64_t) 0, end - size + (std::int64_t) tapeSr / 2); const int n = (int) (end - from);
    if (tapeSr <= 0 || n < (int) (0.05 * tapeSr)) { tell ("There is no input to keep yet: let the track play."); return false; }
    juce::AudioBuffer<float> b (2, n); for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, tape[c][(size_t) ((from + i) % size)]);
    const int fade = juce::jmin (n / 4, (int) (0.003 * tapeSr)); b.applyGainRamp (0, fade, 0, 1); b.applyGainRamp (n - fade, fade, 1, 0); if (b.getMagnitude (0, n) < 1.0e-5f) { tell ("The input was silent: nothing was kept."); return false; }
    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Cabal").getChildFile ("Takes"); dir.createDirectory(); const auto f = dir.getNonexistentChildFile ("Take " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S"), ".wav");
    { auto out = f.createOutputStream(); std::unique_ptr<juce::AudioFormatWriter> w (out != nullptr ? juce::WavAudioFormat().createWriterFor (out.get(), tapeSr, 2, 24, {}, 0) : nullptr); if (w == nullptr) { tell ("The take could not be written to " + dir.getFullPathName() + "."); return false; } out.release(); if (! w->writeFromAudioSampleBuffer (b, 0, n)) { tell ("The take could not be written."); return false; } }
    importSounds ({ f.getFullPathName() }, layer); tell ("The input, " + Str (n / tapeSr, 1) + " s, goes to layer " + Str (layer + 1) + " and stays in Documents, Cabal, Takes."); return true;
}
#endif

juce::AudioProcessorEditor* CabalTraits::createEditor (sk::SkProcessorBase& p)
{
#if CABAL_BENCH
    return cnc::ui::makeBenchWindow (static_cast<CabalProcessor&> (p));
#else
    return cnc::ui::makeWindow (static_cast<CabalProcessor&> (p));
#endif
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CabalProcessor(); }
