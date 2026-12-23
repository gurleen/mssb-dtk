#define REP_HEADER_DATA_FN getRepHeaderData_rep7A28
#include "debug/particle_editor.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "header_rep_data.h"
#include "main/system/scene_task_list.h"
#include "main/system/memory_stack.h"
#include "main/graphics/texture_header.h"
#include "debug/debug_menu.h"
#include "main/file/dvd_cancel.h"
#include "Dolphin/GX/GXFifo.h"
#include "Dolphin/GX/GXGeometry.h"
#include "Dolphin/GX/GXPixel.h"
#include "Dolphin/mtx.h"
#include "Dolphin/pad.h"
#include "stl/mem.h"
#include "main/file/assets.h"
#include "main/system/system_state.h"
#include "main/effects/particle_effects.h"
#include "main/effects/dust.h"
#include "main/file/dvdsys.h"


void (*gParticleEditInputFuncs[2])(void) = {particleEdit_topMenu, particleEdit_editPresets};
void (*gParticleEditDrawFuncs[2])(void) = {particleEdit_drawTopMenu, particleEdit_emitPreview};
u32 particleTexFileDescriptorDebug[4] = {ASSET_PROP_TEAM_STAR};
ParticleBurstParams gParticlePresets[3] = {
    {NULL, 0x0, 0x5, 0x445C0, 0x0, 0x0, 0x4, 0x2, 0x1D4C0, 0x15F90,
     0x0, 0x80, 0xF4240, 0xF4240, -0x7A120, 0x7A120, 0xFFFFFF00, 0x0, -0x6D60, 0x1},
    {NULL, 0x0, 0xA, 0x130B0, 0xEA60, 0xC350, 0xC, 0x6, 0x1A9C8, 0x18A88,
     0x0, 0x28, 0x44AA20, 0x90F560, -0xF4240, 0x44AA20, 0xFFFFFF00, 0x0, 0x0, 0x0},
    {NULL, 0x0, 0x3, 0x15F90, 0x186A0, 0x2710, 0x14, 0xA, 0x19258, 0x19E0F,
     0x0, 0x3C, 0x989680, 0x112A880, 0xF4240, -0xF4240, 0x3C3C3C00, 0x0, 0x0, 0x0},
};
/* spawnFireball's parameters; the menu labels give the names. */
FireballPreset gFireballPreset = {
    NULL, 20, 8, 7, 250000, 50000, 550000, 0, 0xFF, {12, 13, 14, 15, 16, 17, 18, 19},
};
/* Every row edits one value: kind, label, range, the three steps, address. */
DebugMenuItem gFire0Items[15] = {
    {0, "NUM     ", 1, 100, {1, 10, 20}, &gParticlePresets[0].count},
    {1, "SIZE    ", 10, 10000000, {100, 10, 1000}, &gParticlePresets[0].scale},
    {1, "SPEED   ", 0, 10000000, {100, 10, 1000}, &gParticlePresets[0].speed},
    {1, "SLOWDOWN", 0, 10000000, {100, 10, 1000}, &gParticlePresets[0].velocityFactor},
    {0, "LIFE    ", 1, 100, {1, 10, 20}, &gParticlePresets[0].life},
    {0, "LIFETURN", 1, 100, {1, 10, 20}, &gParticlePresets[0].fadeInFrames},
    {1, "SCALE UP", 0, 10000000, {100, 10, 1000}, &gParticlePresets[0].initialScaleFactor},
    {1, "SCALE DN", 0, 10000000, {100, 10, 1000}, &gParticlePresets[0].finalScaleFactor},
    {0, "MAXALPHA", 0, 255, {1, 10, 20}, &gParticlePresets[0].peakAlpha},
    {1, "SP ANGLE", 0, 10000000, {100, 10, 1000}, &gParticlePresets[0].tiltSpread},
    {1, "HANG MAX", 0, 18000000, {100000, 10000, 1000000}, &gParticlePresets[0].yawSpread},
    {1, "VANG MIN", -18000000, 18000000, {100000, 10000, 1000000}, &gParticlePresets[0].pitchMin},
    {1, "VANG MAX", -18000000, 18000000, {100000, 10000, 1000000}, &gParticlePresets[0].pitchMax},
    {1, "BIAS    ", -10000000, 10000000, {100, 10, 1000}, &gParticlePresets[0].offset},
    {0},
};
DebugMenuItem gFire1Items[14] = {
    {0, "NUM     ", 1, 100, {1, 10, 20}, &gParticlePresets[1].count},
    {1, "SIZE    ", 10, 10000000, {100, 10, 1000}, &gParticlePresets[1].scale},
    {1, "SPEED   ", 0, 10000000, {100, 10, 1000}, &gParticlePresets[1].speed},
    {1, "SLOWDOWN", 0, 10000000, {100, 10, 1000}, &gParticlePresets[1].velocityFactor},
    {0, "LIFE    ", 1, 100, {1, 10, 20}, &gParticlePresets[1].life},
    {0, "LIFETURN", 1, 100, {1, 10, 20}, &gParticlePresets[1].fadeInFrames},
    {1, "SCALE UP", 0, 10000000, {100, 10, 1000}, &gParticlePresets[1].initialScaleFactor},
    {1, "SCALE DN", 0, 10000000, {100, 10, 1000}, &gParticlePresets[1].finalScaleFactor},
    {0, "MAXALPHA", 0, 255, {1, 10, 20}, &gParticlePresets[1].peakAlpha},
    {1, "SP ANGLE", 0, 10000000, {100, 10, 1000}, &gParticlePresets[1].tiltSpread},
    {1, "HANG MAX", 0, 18000000, {100000, 10000, 1000000}, &gParticlePresets[1].yawSpread},
    {1, "VANG MIN", -18000000, 18000000, {100000, 10000, 1000000}, &gParticlePresets[1].pitchMin},
    {1, "VANG MAX", -18000000, 18000000, {100000, 10000, 1000000}, &gParticlePresets[1].pitchMax},
    {0},
};
DebugMenuItem gSmokeItems[14] = {
    {0, "NUM     ", 1, 100, {1, 10, 20}, &gParticlePresets[2].count},
    {1, "SIZE    ", 10, 10000000, {100, 10, 1000}, &gParticlePresets[2].scale},
    {1, "SPEED   ", 0, 10000000, {100, 10, 1000}, &gParticlePresets[2].speed},
    {1, "SLOWDOWN", 0, 10000000, {100, 10, 1000}, &gParticlePresets[2].velocityFactor},
    {0, "LIFE    ", 1, 100, {1, 10, 20}, &gParticlePresets[2].life},
    {0, "LIFETURN", 1, 100, {1, 10, 20}, &gParticlePresets[2].fadeInFrames},
    {1, "SCALE UP", 0, 10000000, {100, 10, 1000}, &gParticlePresets[2].initialScaleFactor},
    {1, "SCALE DN", 0, 10000000, {100, 10, 1000}, &gParticlePresets[2].finalScaleFactor},
    {0, "MAXALPHA", 0, 255, {1, 10, 20}, &gParticlePresets[2].peakAlpha},
    {1, "SP ANGLE", 0, 10000000, {100, 10, 1000}, &gParticlePresets[2].tiltSpread},
    {1, "HANG MAX", 0, 18000000, {100000, 10000, 1000000}, &gParticlePresets[2].yawSpread},
    {1, "VANG MIN", -18000000, 18000000, {100000, 10000, 1000000}, &gParticlePresets[2].pitchMin},
    {1, "VANG MAX", -18000000, 18000000, {100000, 10000, 1000000}, &gParticlePresets[2].pitchMax},
    {0},
};
DebugMenuItem gFireballItems[7] = {
    {0, "NUM     ", 2, 8, {1, 1, 1}, &gFireballPreset.num},
    {0, "TAILNUM ", 1, 7, {1, 1, 1}, &gFireballPreset.tailNum},
    {1, "SIZE    ", 10, 10000000, {100, 10, 1000}, &gFireballPreset.size},
    {1, "TAILSIZE", 10, 10000000, {100, 10, 1000}, &gFireballPreset.tailSize},
    {1, "LENGTH  ", 10, 10000000, {100, 10, 1000}, &gFireballPreset.length},
    {0, "CENTER  ", 0, 7, {1, 1, 1}, &gFireballPreset.center},
    {0},
};

/* Rows of the menu. */
enum PARTICLE_ROW {
    PARTICLE_ROW_LOOP,
    PARTICLE_ROW_SCALE,
    PARTICLE_ROW_RADIUS,
    PARTICLE_ROW_FIRE_0, // this and the rest open their item list
    PARTICLE_ROW_FIRE_1,
    PARTICLE_ROW_SMOKE,
    PARTICLE_ROW_FIREBALL,
    PARTICLE_ROW_COUNT,
};

#define PARTICLE_SCENE ((ParticleEditScene *)currentDrawingItem)

// .text:0x00028200 size:0xF4
void particleEdit_init(void) {
    ParticleEditScene *item = PARTICLE_SCENE;

    item->state = 0;
    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    item->cam = _OSAllocFromHeap(0x20, sizeof(DbgCam));
    dbgCam_init(item->cam);
    item->menu = _OSAllocFromHeap(0x20, sizeof(DebugMenu));
    item->menu->visibleRows = 0x10;
    item->menu->wrap = TRUE;
    item->cam->up.y *= -1.0f;
    item->pos.x = 0.0f;
    item->pos.y = -1.0f;
    item->pos.z = 0.0f;
    item->radius = 1.0f;
    item->scale = 1.0f;
    item->mode = PARTICLE_EDIT_MODE_TOP_MENU;
    item->cursor = 0;
    item->flags = 0;
    PARTICLE_SCENE->func = particleEdit_loadTexture;
}

/* ParticleEditScene.state while particleEdit_loadTexture runs */
enum PARTICLE_EDIT_LOAD_STATE {
    PARTICLE_EDIT_LOAD_START_TEXTURE,
    PARTICLE_EDIT_LOAD_WAIT_TEXTURE,
};

// .text:0x00028118 size:0xE8
void particleEdit_loadTexture(void) {
    ParticleEditScene *item = PARTICLE_SCENE;

    switch (item->state) {
    case PARTICLE_EDIT_LOAD_START_TEXTURE:
        item->state++;
        item->tex = ARAMTransfer(particleTexFileDescriptorDebug, 0, DISK_LOAD_DECOMPRESS, 0);
        // fallthrough
    case PARTICLE_EDIT_LOAD_WAIT_TEXTURE:
        if (g_DiskLoader.loadStatus.bytes[1] == DISK_LOAD_NONE_RUNNING) {
            item->tex = (u8 *)item->tex + *(u32 *)item->tex;
            convertTextureHeader(item->tex);
            particleEdit_setTexture(item->tex);
            PARTICLE_SCENE->func = particleEdit_update;
        }
        break;
    }
}

// .text:0x00027E98 size:0x280
void particleEdit_update(void) {
    ParticleEditScene *item = PARTICLE_SCENE;
    Mtx m;
    Vec v;

    if (item->flags & PARTICLE_EDIT_MENU) {
        gParticleEditInputFuncs[item->mode]();
    } else {
        DbgCamInput input;
        memcpy(&input, &g_PadInput[0].stickX, 6);
        input.lookX = -input.lookX;
        input.moveFwd = g_PadInput[0].triggerR;
        input.moveBack = g_PadInput[0].triggerL;
        dbgCam_control(PARTICLE_SCENE->cam, g_PadInput[0].hold, g_PadInput[0].trg, g_PadInput[0].rep, &input);
    }
    if (g_PadInput[0].trg & INPUT_BUTTON_START) {
        PARTICLE_SCENE->flags ^= PARTICLE_EDIT_MENU;
    }
    dbgCam_updateMatrices(item->cam);

    item = PARTICLE_SCENE;
    setParticleViewMtx(item->cam->view);
    dbgCam_load(item->cam, 0);
    debugDrawGrid(0x14, 0x14, 1.0f);
    PSMTXScale(m, item->scale, item->scale, item->scale);
    PSMTXTransApply(m, m, item->pos.x, item->pos.y, item->pos.z);
    PSMTXConcat(item->cam->view, m, item->cam->view);
    dbgCam_load(item->cam, 0);
    debugSetupVtxFormat(GX_PASSCLR, 0, FALSE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXDrawSphere1(2);
    PSMTXTrans(m, item->pos.x, item->pos.y, item->pos.z);
    PSMTXConcat(item->cam->view, m, item->cam->view);
    dbgCam_load(item->cam, 0);
    debugSetupVtxFormat(GX_PASSCLR, 0, FALSE);
    GXBegin(GX_LINES, 0, 2);
    GXPosition3f32(item->pos.x, item->pos.y, item->pos.z);
    GXColor1u32(0xFF0000FF);
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = item->radius;
    PSVECAdd(&item->pos, &v, &v);
    GXPosition3f32(v.x, v.y, v.z);
    GXColor1u32(0xFF0000FF);
    gParticleEditDrawFuncs[item->mode]();
    updateAndDrawParticles();
}

// .text:0x00027E50 size:0x48
void particleEdit_exit(void) {
    setMemoryStackLo((void *)g_System.heapLoAfterRel);
    currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
    removeCurrentDrawingItem();
}

// .text:0x00027D6C size:0xE4
void particleEdit_handleInput(void) {
    if (PARTICLE_SCENE->flags & PARTICLE_EDIT_MENU) {
        gParticleEditInputFuncs[PARTICLE_SCENE->mode]();
    } else {
        DbgCamInput input;
        memcpy(&input, &g_PadInput[0].stickX, 6);
        input.lookX = -input.lookX;
        input.moveFwd = g_PadInput[0].triggerR;
        input.moveBack = g_PadInput[0].triggerL;
        dbgCam_control(PARTICLE_SCENE->cam, g_PadInput[0].hold, g_PadInput[0].trg, g_PadInput[0].rep, &input);
    }
    if (g_PadInput[0].trg & INPUT_BUTTON_START) {
        PARTICLE_SCENE->flags ^= PARTICLE_EDIT_MENU;
    }
}

// .text:0x00027BB8 size:0x1B4
void particleEdit_draw(void) {
    ParticleEditScene *item = PARTICLE_SCENE;
    Mtx m;
    Vec v;

    setParticleViewMtx(item->cam->view);
    dbgCam_load(item->cam, 0);
    debugDrawGrid(0x14, 0x14, 1.0f);
    PSMTXScale(m, item->scale, item->scale, item->scale);
    PSMTXTransApply(m, m, item->pos.x, item->pos.y, item->pos.z);
    PSMTXConcat(item->cam->view, m, item->cam->view);
    dbgCam_load(item->cam, 0);
    debugSetupVtxFormat(GX_PASSCLR, 0, FALSE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXDrawSphere1(2);
    PSMTXTrans(m, item->pos.x, item->pos.y, item->pos.z);
    PSMTXConcat(item->cam->view, m, item->cam->view);
    dbgCam_load(item->cam, 0);
    debugSetupVtxFormat(GX_PASSCLR, 0, FALSE);
    GXBegin(GX_LINES, 0, 2);
    GXPosition3f32(item->pos.x, item->pos.y, item->pos.z);
    GXColor1u32(0xFF0000FF);
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = item->radius;
    PSVECAdd(&item->pos, &v, &v);
    GXPosition3f32(v.x, v.y, v.z);
    GXColor1u32(0xFF0000FF);
    gParticleEditDrawFuncs[item->mode]();
    updateAndDrawParticles();
}

// .text:0x00027AD4 size:0xE4
void particleEdit_topMenu(void) {
    ParticleEditScene *item;
    u16 rep = g_PadInput[0].rep;

    item = PARTICLE_SCENE;
    if (rep & INPUT_BUTTON_UP) {
        item->cursor = (item->cursor + 1) % 2;
    } else if (rep & INPUT_BUTTON_DOWN) {
        item->cursor = (item->cursor + 1) % 2;
    } else if (g_PadInput[0].trg & INPUT_BUTTON_A) {
        /* cursor is 0 or 1, so mode can become 2. The table below has two entries, so mode 2 reads past it. Kept as it is. */
        item->mode = item->cursor + 1;
        item->cursor = 0;
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        setMemoryStackLo((void *)g_System.heapLoAfterRel);
        currentDrawingItem->currentDrawingItem->state = SCENE_STATE_DONE;
        removeCurrentDrawingItem();
    }
}

// .text:0x00027AD0 size:0x4
void particleEdit_drawTopMenu(void) {
}

// .text:0x000276CC size:0x404
void particleEdit_editPresets(void) {
    ParticleEditScene *item = PARTICLE_SCENE;

    if (item->flags & PARTICLE_EDIT_PRESET) {
        debugMenuHandleInput(item->menu, g_PadInput[0].hold, g_PadInput[0].trg, g_PadInput[0].rep, g_PadInput[0].triggerR);
        if (g_PadInput[0].hold & INPUT_BUTTON_A) {
            PARTICLE_SCENE->flags &= ~PARTICLE_EDIT_EMIT;
            PARTICLE_SCENE->flags |= PARTICLE_EDIT_EMIT;
        } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
            PARTICLE_SCENE->flags ^= PARTICLE_EDIT_PRESET;
        }
    } else if (g_PadInput[0].rep & INPUT_BUTTON_UP) {
        item->cursor = (item->cursor + PARTICLE_ROW_COUNT - 1) % PARTICLE_ROW_COUNT;
    } else if (g_PadInput[0].rep & INPUT_BUTTON_DOWN) {
        item->cursor = (item->cursor + 1) % PARTICLE_ROW_COUNT;
    } else if (g_PadInput[0].rep & INPUT_BUTTON_LEFT) {
        switch (item->cursor) {
        case PARTICLE_ROW_LOOP:
            item->flags ^= PARTICLE_EDIT_LOOP;
            break;
        case PARTICLE_ROW_SCALE:
            item->scale *= 0.5f;
            break;
        case PARTICLE_ROW_RADIUS:
            item->radius = item->radius - (f32)(item->radius > 1.0f);
            break;
        }
    } else if (g_PadInput[0].rep & INPUT_BUTTON_RIGHT) {
        switch (item->cursor) {
        case PARTICLE_ROW_LOOP:
            item->flags ^= PARTICLE_EDIT_LOOP;
            break;
        case PARTICLE_ROW_SCALE:
            item->scale *= 2.0f;
            break;
        case PARTICLE_ROW_RADIUS:
            item->radius += 1.0f;
            break;
        }
    } else if (g_PadInput[0].hold & INPUT_BUTTON_A) {
        item->menu->top = 0;
        item->menu->index = 0;
        item->menu->count = 0;
        switch (item->cursor) {
        case PARTICLE_ROW_FIRE_0:
            item->menu->title = "Fire 0";
            item->menu->items = gFire0Items;
            PARTICLE_SCENE->flags ^= PARTICLE_EDIT_PRESET;
            break;
        case PARTICLE_ROW_FIRE_1:
            item->menu->title = "Fire 1";
            item->menu->items = gFire1Items;
            PARTICLE_SCENE->flags ^= PARTICLE_EDIT_PRESET;
            break;
        case PARTICLE_ROW_SMOKE:
            item->menu->title = "Smoke";
            item->menu->items = gSmokeItems;
            PARTICLE_SCENE->flags ^= PARTICLE_EDIT_PRESET;
            break;
        case PARTICLE_ROW_FIREBALL:
            item->menu->title = "Fireball";
            item->menu->items = gFireballItems;
            PARTICLE_SCENE->flags ^= PARTICLE_EDIT_PRESET;
            break;
        default:
            item->menu->items = NULL;
            PARTICLE_SCENE->flags &= ~PARTICLE_EDIT_EMIT;
            PARTICLE_SCENE->flags |= PARTICLE_EDIT_EMIT;
            break;
        }
        if (item->menu->items != NULL) {
            while (item->menu->items[item->menu->count].name != NULL) {
                item->menu->count++;
            }
        }
    } else if (g_PadInput[0].trg & INPUT_BUTTON_B) {
        item->mode = PARTICLE_EDIT_MODE_TOP_MENU;
        item->cursor = 0;
    }
}

// .text:0x00027594 size:0x138
void particleEdit_emitPreview(void) {
    ParticleEditScene *item = PARTICLE_SCENE;
    Vec dir;
    Vec local = {0.0f, 0.0f, 0.0f};
    s32 i;

    if ((item->flags & PARTICLE_EDIT_EMIT) || (item->flags & PARTICLE_EDIT_LOOP)) {
        dir.x = 0.0f;
        dir.y = 0.0f;
        dir.z = item->radius;
        for (i = 1; i < 3; i++) {
            spawnParticleBurst(&item->pos, &dir, &gParticlePresets[i], 5);
        }
        spawnFireball(&item->pos, &dir, &gFireballPreset);
        PSVECNormalize(&dir, &dir);
        spawnAlignedParticleBurst(&item->pos, &dir, &local, gParticlePresets, 5);
        PARTICLE_SCENE->flags ^= PARTICLE_EDIT_EMIT;
    }
    if (PARTICLE_SCENE->flags & PARTICLE_EDIT_PRESET) {
        debugMenuDraw(item->menu, 1, 1);
    }
}

// .text:0x00027560 size:0x34
void particleEdit_setTexture(void *tex) {
    gParticlePresets[2].texture = tex;
    gParticlePresets[1].texture = tex;
    gParticlePresets[0].texture = tex;
    gParticlePresets[0].texIndex = 7;
    gParticlePresets[1].texIndex = 7;
    gParticlePresets[2].texIndex = 4;
    gFireballPreset.texture = tex;
}
