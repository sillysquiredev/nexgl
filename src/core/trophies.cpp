#include "nex/core/trophies.hpp"
#include <SDL3/SDL_log.h>
#include "core/defines.hpp"

#ifdef __psp2__
#include <psp2/apputil.h>
#include <psp2/common_dialog.h>
#include <psp2/display.h>
#include <psp2/gxm.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sysmodule.h>
#include <psp2/system_param.h>

#ifndef PSP2_SDK_VERSION
#define PSP2_SDK_VERSION 0x03600011
#endif

extern "C"
{
    typedef struct
    {
        int sdkVersion;
        SceCommonDialogParam commonParam;
        int context;
        int options;
        uint8_t reserved[128];
    } SceNpTrophySetupDialogParam;

    typedef struct
    {
        int result;
        uint8_t reserved[128];
    } SceNpTrophySetupDialogResult;

    int sceNpTrophyInit(void* unk);
    int sceNpTrophyCreateContext(int* context, char* commId, char* commSign, uint64_t options);
    int sceNpTrophyDestroyContext(int context);
    int sceNpTrophySetupDialogInit(SceNpTrophySetupDialogParam* param);
    SceCommonDialogStatus sceNpTrophySetupDialogGetStatus(void);
    int sceNpTrophySetupDialogGetResult(SceNpTrophySetupDialogResult* result);
    int sceNpTrophySetupDialogTerm(void);
    int sceNpTrophyCreateHandle(int* handle);
    int sceNpTrophyDestroyHandle(int handle);
    int sceNpTrophyUnlockTrophy(int ctx, int handle, int id, int* plat_id);
    int sceNpTrophyGetTrophyUnlockState(int ctx, int handle, void* state, uint32_t* count);
}
#endif

namespace NEX::Core
{
#ifdef __psp2__
    namespace
    {
        // Minimal 5x7 font, only the characters used by the message below
        struct Glyph
        {
            char ch;
            uint8_t rows[7];
        };

        constexpr Glyph GLYPHS[] = {
            {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
            {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
            {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
            {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
            {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
            {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
            {'N', {0x11, 0x19, 0x19, 0x15, 0x13, 0x13, 0x11}},
            {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
            {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
            {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
            {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
            {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
            {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
        };

        // Draws one horizontally centred line; characters without a glyph are left blank
        void draw_centered_text(uint32_t* fb, int width, int stride, int y, const char* text)
        {
            constexpr int SCALE = 2;
            constexpr int ADVANCE = 6 * SCALE;

            int length = 0;
            while (text[length] != '\0')
                ++length;

            int x = (width - (length * ADVANCE - SCALE)) / 2;
            for (int i = 0; i < length; ++i, x += ADVANCE)
            {
                for (const Glyph& glyph : GLYPHS)
                {
                    if (glyph.ch != text[i])
                        continue;

                    for (int py = 0; py < 7 * SCALE; ++py)
                        for (int px = 0; px < 5 * SCALE; ++px)
                            if (glyph.rows[py / SCALE] & (0x10 >> (px / SCALE)))
                                fb[(y + py) * stride + x + px] = 0xFFFFFFFF;
                }
            }
        }
    } // namespace
#endif

    TrophyHandler& TrophyHandler::self()
    {
        static TrophyHandler instance;
        return instance;
    }

#ifdef __psp2__
    int TrophyHandler::unlocker_thread(SceSize args, void* argp)
    {
        UNUSED(args);
        UNUSED(argp);
        auto& inst = self();
        for (;;)
        {
            sceKernelWaitSema(inst.m_request_mutex, 1, nullptr);
            int local_trp_id = inst.m_trp_id;
            int trp_handle = -1;
            sceNpTrophyCreateHandle(&trp_handle);
            sceNpTrophyUnlockTrophy(inst.m_context, trp_handle, local_trp_id, &inst.m_plat_id);
            sceKernelSignalSema(inst.m_delivered_mutex, 1);
            sceNpTrophyDestroyHandle(trp_handle);
        }
        return 0;
    }
#endif

    bool TrophyHandler::init()
    {
#ifdef __psp2__
        auto& inst = self();
        if (inst.m_ready)
            return true;

        char comm_id[12] = {0};
        char signature[160] = {static_cast<char>(0xb9),
            static_cast<char>(0xdd),
            static_cast<char>(0xe1),
            static_cast<char>(0x3b),
            0x01,
            0x00};

        sceClibStrncpy(comm_id, "FNAF00001", 10);
        sceSysmoduleLoadModule(SCE_SYSMODULE_NP_TROPHY);
        sceNpTrophyInit(nullptr);

        int res = sceNpTrophyCreateContext(&inst.m_context, comm_id, signature, 0);
        SDL_Log("[TROPHY] sceNpTrophyCreateContext -> 0x%08X", res);
        if (res < 0)
            return false;

        // Temporary GXM + framebuffer setup so SceCommonDialog can install TROPHY.TRP before PVR GLES2 starts
        SceGxmInitializeParams gxmParam{};
        gxmParam.flags = 0;
        gxmParam.displayQueueMaxPendingCount = 2;
        gxmParam.parameterBufferSize = 2 * 1024 * 1024;
        int gxmRes = sceGxmInitialize(&gxmParam);

        constexpr uint32_t W = 960;
        constexpr uint32_t H = 544;
        constexpr uint32_t STRIDE = 960;
        constexpr uint32_t FB_SIZE = (STRIDE * H * 4 + 0xFFFFF) & ~0xFFFFF;

        SceUID fbUid = sceKernelAllocMemBlock("trophy_fb", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, FB_SIZE, nullptr);
        void* fbData = nullptr;
        sceKernelGetMemBlockBase(fbUid, &fbData);
        if (fbData)
        {
            sceClibMemset(fbData, 0, FB_SIZE);
            sceGxmMapMemory(fbData,
                FB_SIZE,
                static_cast<SceGxmMemoryAttribFlags>(SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE));
        }

        constexpr const char* MESSAGE = "CHECKING TROPHIES...";
        constexpr int MESSAGE_Y = (H - 14) / 2; // vertically centred (text is 14 px tall)

        SceGxmSyncObject* syncObj = nullptr;
        sceGxmSyncObjectCreate(&syncObj);

        SceAppUtilInitParam appUtilParam{};
        SceAppUtilBootParam appUtilBootParam{};
        sceAppUtilInit(&appUtilParam, &appUtilBootParam);

        int language = SCE_SYSTEM_PARAM_LANG_ENGLISH_US;
        int enterButton = SCE_SYSTEM_PARAM_ENTER_BUTTON_CROSS;
        sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &language);
        sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_ENTER_BUTTON, &enterButton);

        SceCommonDialogConfigParam commonConfig;
        sceCommonDialogConfigParamInit(&commonConfig);
        commonConfig.language = static_cast<SceSystemParamLang>(language);
        commonConfig.enterButtonAssign = static_cast<SceSystemParamEnterButtonAssign>(enterButton);
        sceCommonDialogSetConfigParam(&commonConfig);

        SceNpTrophySetupDialogParam setupParam;
        sceClibMemset(&setupParam, 0, sizeof(SceNpTrophySetupDialogParam));
        _sceCommonDialogSetMagicNumber(&setupParam.commonParam);
        setupParam.sdkVersion = PSP2_SDK_VERSION;
        setupParam.options = 0;
        setupParam.context = inst.m_context;

        res = sceNpTrophySetupDialogInit(&setupParam);
        SDL_Log("[TROPHY] sceNpTrophySetupDialogInit -> 0x%08X", res);

        if (res >= 0)
        {
            SceDisplayFrameBuf framebuf{};
            framebuf.size = sizeof(framebuf);
            framebuf.base = fbData;
            framebuf.pitch = STRIDE;
            framebuf.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
            framebuf.width = W;
            framebuf.height = H;

            while (sceNpTrophySetupDialogGetStatus() != SCE_COMMON_DIALOG_STATUS_FINISHED)
            {
                SceCommonDialogUpdateParam updateParam{};
                updateParam.renderTarget.colorSurfaceData = fbData;
                updateParam.renderTarget.surfaceType = SCE_GXM_COLOR_SURFACE_LINEAR;
                updateParam.renderTarget.colorFormat = SCE_GXM_COLOR_FORMAT_A8B8G8R8;
                updateParam.renderTarget.width = W;
                updateParam.renderTarget.height = H;
                updateParam.renderTarget.strideInPixels = STRIDE;
                updateParam.displaySyncObject = syncObj;

                // Redrawn every frame in case the dialog paints over the buffer
                if (fbData)
                    draw_centered_text(static_cast<uint32_t*>(fbData), W, STRIDE, MESSAGE_Y, MESSAGE);

                sceCommonDialogUpdate(&updateParam);

                sceDisplaySetFrameBuf(&framebuf, SCE_DISPLAY_SETBUF_NEXTFRAME);

                sceDisplayWaitVblankStart();
            }

            SceNpTrophySetupDialogResult dialogResult{};
            int getRes = sceNpTrophySetupDialogGetResult(&dialogResult);
            sceNpTrophySetupDialogTerm();
            SDL_Log("[TROPHY] SetupDialogResult -> get=0x%08X, res=0x%08X", getRes, dialogResult.result);
            if (getRes < 0 || dialogResult.result != 0)
                res = -1;
        }

        // Tear down temporary GXM so PVR GLES2 initializes cleanly right after
        if (syncObj)
            sceGxmSyncObjectDestroy(syncObj);
        if (fbData)
            sceGxmUnmapMemory(fbData);
        if (fbUid >= 0)
            sceKernelFreeMemBlock(fbUid);
        if (gxmRes >= 0)
            sceGxmTerminate();

        if (res < 0)
        {
            sceNpTrophyDestroyContext(inst.m_context);
            inst.m_context = -1;
            return false;
        }

        // Starting trophy unlocker thread
        inst.m_delivered_mutex = sceKernelCreateSema("trps delivery", 0, 1, 1, nullptr);
        inst.m_request_mutex = sceKernelCreateSema("trps request", 0, 0, 1, nullptr);
        SceUID unlocker_thd = sceKernelCreateThread(
            "trophies unlocker", &TrophyHandler::unlocker_thread, 0x10000100, 0x10000, 0, 0, nullptr);
        sceKernelStartThread(unlocker_thd, 0, nullptr);

        // Getting current trophy unlocks state
        int trp_handle = -1;
        uint32_t dummy = 0;
        sceNpTrophyCreateHandle(&trp_handle);
        sceNpTrophyGetTrophyUnlockState(inst.m_context, trp_handle, &inst.m_unlocks, &dummy);
        sceNpTrophyDestroyHandle(trp_handle);

        inst.m_ready = true;
        SDL_Log("[TROPHY] Ready!");
        return true;
#else
        return false;
#endif
    }

    bool TrophyHandler::is_unlocked(uint32_t id)
    {
#ifdef __psp2__
        auto& inst = self();
        if (inst.m_ready)
            return (inst.m_unlocks.unk[id >> 5] & (1u << (id & 31))) > 0;
#else
        UNUSED(id);
#endif
        return false;
    }

    void TrophyHandler::unlock(uint32_t id)
    {
#ifdef __psp2__
        auto& inst = self();
        if (inst.m_ready && !is_unlocked(id))
        {
            inst.m_unlocks.unk[id >> 5] |= (1u << (id & 31));
            sceKernelWaitSema(inst.m_delivered_mutex, 1, nullptr);
            inst.m_trp_id = static_cast<int>(id);
            sceKernelSignalSema(inst.m_request_mutex, 1);
        }
#else
        UNUSED(id);
#endif
    }
} // namespace NEX::Core