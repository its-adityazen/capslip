#pragma once

#include <cstdint>

namespace capslip {

// Hardware scan codes (PS/2 Set 1) for the six keys physically bordering Caps Lock.
// Using scan codes instead of virtual-key codes keeps detection consistent across
// keyboard layouts (QWERTY, Dvorak, Colemak, etc.).
inline constexpr bool IsNeighborScanCode(std::uint32_t scanCode, bool isExtended) noexcept {
    if (isExtended) {
        return false;
    }

    switch (scanCode) {
        case 0x0F: // Tab
        case 0x10: // Q
        case 0x1E: // A
        case 0x1F: // S
        case 0x2A: // Left Shift
        case 0x2C: // Z
            return true;
        default:
            return false;
    }
}

// Tracks recent presses on keys next to Caps Lock and decides whether an
// incoming Caps Lock event is an accidental slip while typing.
class SlipDetector {
public:
    static constexpr std::uint64_t kDefaultWindowMs = 300;

    explicit constexpr SlipDetector(std::uint64_t windowMs = kDefaultWindowMs) noexcept
        : windowMs_(windowMs) {}

    // Returns true if the event should be swallowed (blocked from reaching the OS).
    bool ProcessKey(
        std::uint32_t vkCode,
        std::uint32_t scanCode,
        bool isExtended,
        bool isKeyDown,
        bool isKeyUp,
        std::uint64_t nowMs
    ) noexcept {
        if (isKeyDown && IsNeighborScanCode(scanCode, isExtended)) {
            lastNeighborMs_ = nowMs;
            hasNeighborPress_ = true;
            return false;
        }

        // Virtual-key 0x14 is VK_CAPITAL (Caps Lock).
        if (vkCode != 0x14) {
            return false;
        }

        if (isKeyDown) {
            // Only evaluate on the initial press so holding the key doesn't flip state mid-repeat.
            if (!capsDown_) {
                capsDown_ = true;
                capsBlocked_ = hasNeighborPress_ && ((nowMs - lastNeighborMs_) <= windowMs_);
            }
            return capsBlocked_;
        }

        if (isKeyUp) {
            // Swallow the matching key-up as well so applications never see an orphan release.
            const bool shouldBlock = capsBlocked_;
            capsDown_ = false;
            capsBlocked_ = false;
            return shouldBlock;
        }

        return false;
    }

private:
    std::uint64_t windowMs_;
    std::uint64_t lastNeighborMs_ = 0;
    bool hasNeighborPress_ = false;
    bool capsDown_ = false;
    bool capsBlocked_ = false;
};

} // namespace capslip
