#pragma once

#include <cstdint>

#ifdef __psp2__
#include <psp2/types.h>
#endif

// TODO: check this in detail, it is mostly AI.

namespace NEX::Core
{
    struct TrophyHandler
    {
        static bool init();
        static bool is_unlocked(uint32_t id);
        static void unlock(uint32_t id);

      private:
        bool m_ready = false;

#ifdef __psp2__
        struct UnlockState
        { uint32_t unk[4]{}; };

        int m_context = -1;
        int m_plat_id = -1;
        volatile int m_trp_id = -1;

        UnlockState m_unlocks{};
        SceUID m_request_mutex = -1;
        SceUID m_delivered_mutex = -1;

        static int unlocker_thread(SceSize args, void* argp);
#endif

        TrophyHandler() = default;
        static TrophyHandler& self();
    };
} // namespace NEX::Core
