/**
 ******************************************************************************
 * @file    HeldButtons.hpp
 * @brief   Held-button actions: which app a held button or chord starts.
 ******************************************************************************
 * Pure helpers, with no dependency on the firmware, so they run in the host
 * tests. The backend turns the buttons currently down into a mask and asks
 * which app, if any, that exact combination is bound to.
 ******************************************************************************
 */

#ifndef __HELD_BUTTONS_HPP
#define __HELD_BUTTONS_HPP

#include "WatchSettingsLocal.hpp"

#include <cstdint>
#include <cstring>
#include <string_view>

namespace HeldButtons
{

/// One bit per hardware button, in IButtons::Id order (SW1..SW4).
inline constexpr uint8_t kUp     = 1u << 0;     ///< L1 / SW1
inline constexpr uint8_t kSelect = 1u << 1;     ///< R1 / SW2
inline constexpr uint8_t kDown   = 1u << 2;     ///< L2 / SW3
inline constexpr uint8_t kBack   = 1u << 3;     ///< R2 / SW4

/// The combinations that can be bound.
inline constexpr uint8_t kDownMask       = kDown;
inline constexpr uint8_t kBackMask       = kBack;
inline constexpr uint8_t kDownSelectMask = kDown | kSelect;
inline constexpr uint8_t kUpSelectMask   = kUp | kSelect;
inline constexpr uint8_t kUpMask         = kUp;

/// Two Up clicks this close together (press to press) are a double tap.
inline constexpr uint32_t kDoubleTapMs = 500;

/**
 * @brief   Whether a press follows the previous one closely enough to be the
 *          second half of a double tap.
 * @param   prevMs: uptime of the previous press.
 * @param   nowMs: uptime of this press.
 * @note    Unsigned subtraction, so it holds across the 32-bit wrap.
 */
inline constexpr bool isDoubleTap(uint32_t prevMs, uint32_t nowMs)
{
    return static_cast<uint32_t>(nowMs - prevMs) <= kDoubleTapMs;
}

/**
 * @brief   The app bound to exactly this set of held buttons.
 * @param   mask: the buttons down now, as a mask of the bits above.
 * @param   cfg: the configured bindings.
 * @retval  uappID to start; 0 when the combination is not bound, or is bound
 *          to nothing. For Down alone it can be kMusicControl, which is not an
 *          app: the caller opens the media controls instead.
 */
inline uint64_t appFor(uint8_t mask, const WatchSettingsLocal::HeldButtons &cfg)
{
    switch (mask) {
        case kDownMask:         return cfg.down;
        case kBackMask:         return cfg.back;
        case kUpMask:           return cfg.up;
        case kDownSelectMask:   return cfg.downSelect;
        case kUpSelectMask:     return cfg.upSelect;
        default:                return 0;
    }
}

/// Characters in a rendered app ID: 64 bits as hex.
inline constexpr unsigned kIdDigits = 16;

/**
 * @brief   Read an app ID written as hex digits.
 * @param   text: up to 16 hex digits; empty means "none" and gives 0.
 * @param   out: the ID; untouched when the text is not one.
 * @retval  true if the text was empty or a valid ID.
 * @note    Anything longer than an ID, or holding another character, is
 *          refused outright: reading the first digits of it would name some
 *          other app rather than fail.
 */
inline bool parseId(std::string_view text, uint64_t &out)
{
    if (text.size() > kIdDigits) {
        return false;
    }

    uint64_t id = 0;
    for (char c : text) {
        unsigned digit;
        if (c >= '0' && c <= '9') {
            digit = static_cast<unsigned>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            digit = static_cast<unsigned>(c - 'a') + 10;
        } else if (c >= 'A' && c <= 'F') {
            digit = static_cast<unsigned>(c - 'A') + 10;
        } else {
            return false;
        }
        id = (id << 4) | digit;
    }

    out = id;
    return true;
}

/// The text that stands for the media controls in the settings file.
inline constexpr std::string_view kMusicText = "music";

/// The text that stands for opening the app menu in the settings file.
inline constexpr std::string_view kMenuText = "menu";

/**
 * @brief   Read what a settings-file entry binds a gesture to.
 * @param   text: an app ID as parseId() reads it, or "music".
 * @param   allowMusic: whether "music" is accepted; only the Down and Up+Select gestures
 *          have media controls to open.
 * @param   out: the binding; untouched when the text is not one.
 * @retval  true if the text was a valid binding.
 */
inline bool parseBinding(std::string_view text, bool allowMusic, uint64_t &out,
                         bool allowMenu = false)
{
    if (text == kMenuText) {
        if (!allowMenu) {
            return false;
        }
        out = WatchSettingsLocal::HeldButtons::kMenu;
        return true;
    }
    if (text == kMusicText) {
        if (!allowMusic) {
            return false;
        }
        out = WatchSettingsLocal::HeldButtons::kMusicControl;
        return true;
    }
    uint64_t id = 0;
    if (!parseId(text, id) || id == WatchSettingsLocal::HeldButtons::kMusicControl ||
        id == WatchSettingsLocal::HeldButtons::kMenu) {
        // The reserved value is not an app ID, so it cannot be spelled as one.
        return false;
    }
    out = id;
    return true;
}

/**
 * @brief   Write an app ID as hex digits.
 * @param   id: the ID; 0 renders as an empty string, meaning "none".
 * @param   out: receives 16 upper-case digits and a terminator, or just the
 *          terminator for 0.
 * @note    Done a nibble at a time: the firmware's C library has no 64-bit
 *          printf, and drops half of the ID rather than saying so.
 */
inline void formatId(uint64_t id, char (&out)[kIdDigits + 1])
{
    if (id == 0) {
        out[0] = '\0';
        return;
    }

    static constexpr char kHexDigits[] = "0123456789ABCDEF";
    for (int i = kIdDigits - 1; i >= 0; --i) {
        out[i] = kHexDigits[id & 0xF];
        id >>= 4;
    }
    out[kIdDigits] = '\0';
}

/**
 * @brief   Write a binding for the settings file: "music", an ID, or empty.
 * @param   binding: what a gesture is bound to.
 * @param   out: at least kIdDigits + 1 characters.
 */
inline void formatBinding(uint64_t binding, char (&out)[kIdDigits + 1])
{
    if (binding == WatchSettingsLocal::HeldButtons::kMusicControl) {
        std::memcpy(out, kMusicText.data(), kMusicText.size());
        out[kMusicText.size()] = '\0';
        return;
    }
    if (binding == WatchSettingsLocal::HeldButtons::kMenu) {
        std::memcpy(out, kMenuText.data(), kMenuText.size());
        out[kMenuText.size()] = '\0';
        return;
    }
    formatId(binding, out);
}

} // namespace HeldButtons

#endif /* __HELD_BUTTONS_HPP */
