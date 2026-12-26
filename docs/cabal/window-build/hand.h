// Real mouse and key events sent through the window's peer.
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool); }
struct Hand
{
    juce::Component& top; juce::int64 clock = juce::Time::currentTimeMillis(); std::function<void()> audio; int bad = 0, good = 0;
    using MK = juce::ModifierKeys; static constexpr int L = MK::leftButtonModifier, Rt = MK::rightButtonModifier;
    void pump (int ms) { const auto e = juce::Time::getMillisecondCounter() + (juce::uint32) ms; do { if (! juce::detail::dispatchNextMessageOnSystemQueue (true)) juce::Thread::sleep (1); if (audio) audio(); } while (juce::Time::getMillisecondCounter() < e); }
    P2 at (juce::Component& c, P2 q) { return top.getLocalPoint (&c, q); }
    void ev (P2 w, int mods, int dt = 16) { clock += dt; MK::currentModifiers = MK (mods); if (auto* p = top.getPeer()) p->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, w, MK (mods), 0.5f, 0, clock); }
    void drag (P2 a, P2 b, int mods = 0, int but = L, int steps = 12, int hold = 0) { ev (a, mods, 1500); ev (a, mods | but); for (int i = 1; i <= steps; ++i) { ev (a + (b - a) * ((float) i / (float) steps), mods | but); pump (8); } if (hold) pump (hold); ev (b, mods); MK::currentModifiers = MK(); pump (90); }
    void move (P2 a) { ev (a, 0, 100); ev (a + P2 (1, 0), 0); ev (a, 0); pump (120); }
    void click (P2 a, int mods = 0, int but = L) { ev (a, mods, 1500); ev (a, mods | but); ev (a, mods); MK::currentModifiers = MK(); pump (90); }
    void twice (P2 a) { ev (a, 0, 1500); ev (a, L); ev (a, 0); ev (a, L, 90); ev (a, 0); MK::currentModifiers = MK(); pump (90); }
    void wheel (P2 a, float dy, int mods = 0) { ev (a, mods, 1500); MK::currentModifiers = MK (mods); juce::MouseWheelDetails d {}; d.deltaY = dy; clock += 200; if (auto* p = top.getPeer()) p->handleMouseWheel (juce::MouseInputSource::InputSourceType::mouse, a, clock, d); MK::currentModifiers = MK(); pump (60); }
    bool key (int code, juce::juce_wchar ch = 0, int mods = 0) { bool r = false; if (auto* p = top.getPeer()) r = p->handleKeyPress (juce::KeyPress (code, MK (mods), ch)); pump (60); return r; }
    void type (const char* s) { if (auto* t = dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent())) { t->setText (s, false); key (juce::KeyPress::returnKey); } }
    static bool typing() { return dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr; }
    static bool menuUp() { return juce::Component::getNumCurrentlyModalComponents() > 0; }
    void shut() { juce::PopupMenu::dismissAllActiveMenus(); pump (120); }
    void is (bool ok, const char* what, juce::String more = {}) { (ok ? good : bad)++; std::printf ("%s %s %s\n", ok ? "ok  " : "FAIL", what, ok ? "" : more.toRawUTF8()); std::fflush (stdout); }
};
template <class T, class F> static T* seek (juce::Component& c, F&& ok) { for (auto* k : c.getChildren()) { if (! k->isVisible()) continue; if (auto* t = dynamic_cast<T*> (k)) if (ok (*t)) return t; if (auto* t = seek<T> (*k, ok)) return t; } return nullptr; }
