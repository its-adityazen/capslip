#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace capslip {

struct SlipStats {
    static constexpr std::size_t kBucketCount = 5;

    std::uint64_t blocked = 0;
    std::uint64_t allowed = 0;

    // Blocked buckets by ms since last neighbor key:
    // [0] 0-150ms, [1] 151-300ms, [2] 301-500ms, [3] 501-750ms, [4] 751+ms
    std::array<std::uint64_t, kBucketCount> blockedBuckets{};

    // Allowed buckets by ms since last neighbor key:
    // [0] <=500ms, [1] 501-900ms, [2] 901-1500ms, [3] 1501-3000ms, [4] >3000ms or idle
    std::array<std::uint64_t, kBucketCount> allowedBuckets{};
};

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

inline constexpr std::size_t BlockedBucketIndex(std::uint64_t deltaMs) noexcept {
    if (deltaMs <= 150) return 0;
    if (deltaMs <= 300) return 1;
    if (deltaMs <= 500) return 2;
    if (deltaMs <= 750) return 3;
    return 4;
}

inline constexpr std::size_t AllowedBucketIndex(bool hasNeighborPress, std::uint64_t deltaMs) noexcept {
    if (!hasNeighborPress || deltaMs > 3000) return 4;
    if (deltaMs <= 500) return 0;
    if (deltaMs <= 900) return 1;
    if (deltaMs <= 1500) return 2;
    return 3;
}

// Tracks recent presses on keys next to Caps Lock and decides whether an
// incoming Caps Lock event is an accidental slip while typing.
class SlipDetector {
public:
    static constexpr std::uint64_t kDefaultWindowMs = 900;
    static constexpr std::uint64_t kMinWindowMs = 50;
    static constexpr std::uint64_t kMaxWindowMs = 5000;

    explicit constexpr SlipDetector(
        std::uint64_t windowMs = kDefaultWindowMs,
        SlipStats initialStats = {}
    ) noexcept
        : windowMs_(ClampWindowMs(windowMs)), stats_(initialStats) {}

    static constexpr std::uint64_t ClampWindowMs(std::uint64_t ms) noexcept {
        if (ms < kMinWindowMs) return kMinWindowMs;
        if (ms > kMaxWindowMs) return kMaxWindowMs;
        return ms;
    }

    void SetWindowMs(std::uint64_t ms) noexcept {
        windowMs_ = ClampWindowMs(ms);
    }

    std::uint64_t WindowMs() const noexcept {
        return windowMs_;
    }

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
                const std::uint64_t deltaMs = hasNeighborPress_ ? (nowMs - lastNeighborMs_) : 0;
                capsBlocked_ = hasNeighborPress_ && (deltaMs <= windowMs_);

                if (capsBlocked_) {
                    ++stats_.blocked;
                    ++stats_.blockedBuckets[BlockedBucketIndex(deltaMs)];
                } else {
                    ++stats_.allowed;
                    ++stats_.allowedBuckets[AllowedBucketIndex(hasNeighborPress_, deltaMs)];
                }
                dirty_ = true;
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

    const SlipStats& Stats() const noexcept { return stats_; }
    void ResetStats() noexcept {
        stats_ = {};
        dirty_ = true;
    }
    bool IsDirty() const noexcept { return dirty_; }
    void ClearDirty() noexcept { dirty_ = false; }

private:
    std::uint64_t windowMs_;
    std::uint64_t lastNeighborMs_ = 0;
    bool hasNeighborPress_ = false;
    bool capsDown_ = false;
    bool capsBlocked_ = false;
    SlipStats stats_{};
    bool dirty_ = false;
};

} // namespace capslip
