#ifndef IG_KEYBOARD_H
#define IG_KEYBOARD_H
#include "link_cable.h"
#include <deque>

// insideGadgets CH559/AVR adapter: the GB clocks one queued byte per transfer.
// v1: the manufacturer's v1.0 keyboard encoding and bbbbbr's three-byte mouse firmware.
// v2: the raw HID event firmware (insideGadgetsUSB README, "Wire behavior"): a key press is its
// HID usage, F0 <usage> its release, modifiers E0-E7 like keys, E8 <dx> <dy> mouse motion,
// E9 <wheel>, EB-EF mouse buttons (F0 <button> released).
class IGKeyboard {
public:
    explicit IGKeyboard(bool v2 = false) : m_v2(v2), m_hover_tail(false), m_buttons(0) {}
    void Reset() { m_queue.clear(); m_hover_tail = false; m_buttons = 0; }
    bool IsV2() const { return m_v2; }
    bool QueueKey(u8 hid, bool shift); // v1: a press (the firmware sends no releases)
    bool QueueKeyEvent(u8 hid, bool down); // v2: a press or release, modifiers included
    bool QueueMouse(int dx, int dy, u8 buttons); // buttons: bit 0 left, 1 right, 2 middle
    bool QueueWheel(int wheel); // v2: positive is up
    bool QueueBytes(const u8* bytes, int count); // v2: raw stream bytes (gamepads, tests)
    static void StartCallback(u64, u64, u32, u8, u32, u8*, void*);
private:
    bool QueueMouseV2(int dx, int dy, u8 buttons);
    bool m_v2;
    bool m_hover_tail; // the queue ends with a complete, coalescible mouse report
    u8 m_buttons; // v2: the buttons the GB was last told are down
    std::deque<u8> m_queue;
};
#endif
