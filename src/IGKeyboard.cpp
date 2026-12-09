#include "IGKeyboard.h"
#include <algorithm>
#include <cstdlib>

bool IGKeyboard::QueueKey(u8 hid, bool shift) {
    if (m_v2) return QueueKeyEvent(hid, true) && QueueKeyEvent(hid, false);
    if (!hid || hid >= 0xE0 || m_queue.size() >= 256) return false;
    m_queue.push_back(u8(hid + (shift ? 61 : 93)));
    m_hover_tail = false;
    return true;
}
bool IGKeyboard::QueueKeyEvent(u8 hid, bool down) {
    if (!m_v2 || hid < 4 || (hid >= 0xE8 && hid <= 0xEA) || hid >= 0xF0 || m_queue.size() + 2 > 256) return false;
    if (!down) m_queue.push_back(0xF0);
    m_queue.push_back(hid);
    return true;
}
bool IGKeyboard::QueueWheel(int wheel) {
    if (!m_v2 || !wheel) return false;
    wheel = std::max(-128, std::min(127, wheel));
    if (m_queue.size() + 2 > 256) return false;
    m_queue.push_back(0xE9);
    m_queue.push_back(u8(wheel));
    return true;
}
bool IGKeyboard::QueueBytes(const u8* bytes, int count) {
    if (!m_v2 || count < 0 || m_queue.size() + count > 256) return false;
    m_queue.insert(m_queue.end(), bytes, bytes + count);
    return true;
}
// As the firmware sends a report: motion (split into signed bytes), then button releases, then presses.
bool IGKeyboard::QueueMouseV2(int dx, int dy, u8 buttons) {
    buttons &= 7;
    int moves = std::max(std::abs(dx) > 0 || std::abs(dy) > 0 ? 1 : 0,
        std::max((std::abs(dx) + 126) / 127, (std::abs(dy) + 126) / 127));
    int edges = 0;
    for (int bit = 0; bit < 3; ++bit) if ((buttons ^ m_buttons) & (1 << bit)) edges += buttons & (1 << bit) ? 1 : 2;
    if (m_queue.size() + moves * 3 + edges > 256) return false;
    while (dx || dy) {
        int x = std::max(-127, std::min(127, dx)), y = std::max(-127, std::min(127, dy));
        m_queue.push_back(0xE8);
        m_queue.push_back(u8(x));
        m_queue.push_back(u8(y));
        dx -= x; dy -= y;
    }
    for (int bit = 0; bit < 3; ++bit)
        if (m_buttons & ~buttons & (1 << bit)) { m_queue.push_back(0xF0); m_queue.push_back(u8(0xEB + bit)); }
    for (int bit = 0; bit < 3; ++bit)
        if (buttons & ~m_buttons & (1 << bit)) m_queue.push_back(u8(0xEB + bit));
    m_buttons = buttons;
    return true;
}
bool IGKeyboard::QueueMouse(int dx, int dy, u8 buttons) {
    if (dx < -10795 || dx > 10795 || dy < -10795 || dy > 10795) return false;
    if (m_v2) return QueueMouseV2(dx, dy, buttons);
    // Coalesce hover motion which the GB has not begun clocking yet. Preserve
    // button-down reports and every edge so clicks and drags keep their anchors.
    if (m_hover_tail && !(buttons & 7) && m_queue.size() >= 3) {
        size_t at = m_queue.size() - 3;
        u8 flags = m_queue[at];
        if (!(flags & 7)) {
            int x = (m_queue[at+1] & 127) * (flags & 0x10 ? 1 : -1) + dx;
            int y = (m_queue[at+2] & 127) * (flags & 0x20 ? 1 : -1) + dy;
            if (x >= -127 && x <= 127 && y >= -127 && y <= 127) {
                m_queue[at] = 0x40 | (x >= 0 ? 0x10 : 0) | (y >= 0 ? 0x20 : 0);
                m_queue[at+1] = 0x80 | std::abs(x);
                m_queue[at+2] = 0x80 | std::abs(y);
                return true;
            }
        }
    }
    // Keep each report atomic, including zero movement and button releases.
    int packets = std::max(1, std::max((std::abs(dx)+126)/127, (std::abs(dy)+126)/127));
    if (packets > 85 || m_queue.size() + packets*3 > 256) return false;
    do {
        int x = std::max(-127, std::min(127, dx)), y = std::max(-127, std::min(127, dy));
        m_queue.push_back(0x40 | (buttons & 7) | (x >= 0 ? 0x10 : 0) | (y >= 0 ? 0x20 : 0));
        m_queue.push_back(0x80 | std::abs(x));
        m_queue.push_back(0x80 | std::abs(y));
        dx -= x; dy -= y;
    } while (dx || dy);
    m_hover_tail = !(buttons & 7);
    return true;
}
void IGKeyboard::StartCallback(u64, u64, u32, u8, u32, u8* incoming, void* data) {
    IGKeyboard* device = static_cast<IGKeyboard*>(data);
    if (!incoming || !device) return;
    *incoming = 0; // AVR idle byte, not an unplugged cable's $FF
    if (!device->m_queue.empty()) {
        *incoming = device->m_queue.front();
        device->m_queue.pop_front();
    }
}
