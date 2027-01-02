#ifndef _config_h_
#define _config_h_

/*---------------------------------------------------------------------------
    CraftXB - config.h
    Global compile-time configuration.

    World, rendering, memory budget, and controller mapping constants.
    All values tuned conservatively for 64MB headroom on a 128MB Xbox.

    Controller mapping values match BTN_* constants in input.h exactly.
    Hex literals used here so config.h stays self-contained (no include
    dependency on input.h).
---------------------------------------------------------------------------*/

/* --- debug --------------------------------------------------------------- */
#define DEBUG               0
#define TRACE_ON            1     /* D:\xbcraft.log, see trace.h           */

/* --- world / db ---------------------------------------------------------- */
#define DB_PATH             Slot_Path("craft.db")   /* slot.h             */
#define WORLD_SEED          12345     /* change for a new world            */
#define USE_CACHE           1
#define DAY_LENGTH          600       /* seconds per full day/night cycle    */
#define COMMIT_INTERVAL     15        /* seconds between autosaves          */

/* --- world bounds -------------------------------------------------------- */
#define WORLD_Y_MIN         0         /* minimum block Y coordinate          */
#define WORLD_Y_MAX         256       /* maximum block Y coordinate (exclusive) */

/* --- chunk geometry ------------------------------------------------------ */
#define CHUNK_SIZE          32        /* blocks per chunk side               */

/* --- render radii (64MB-safe) ------------------------------------------- */
/* The runtime view distance (g_view_distance) drives all three radii:
       draw   = view
       create = view + 1   (a chunk is meshed only once its neighbours exist)
       delete = view + 2   (hysteresis, so chunk edges do not thrash)       */
#define VIEW_DIST_DEFAULT   3
#define VIEW_DIST_MIN       2
#define VIEW_DIST_MAX_64MB  3
#define VIEW_DIST_MAX_128MB 5

/* Loaded chunks live in a CHUNK_TABLE x CHUNK_TABLE table indexed by the low
   bits of (p,q).  Must be a power of 2 and larger than 2 * delete radius.  */
#define CHUNK_TABLE         16

/* Milliseconds per frame that chunk streaming may use.  Raise it if fast
   flying outruns the terrain; lower it if streaming costs frames.          */
#define STREAM_BUDGET_MS    4.0f

/* --- lighting ------------------------------------------------------------ */
/* 1 = sunlight and torchlight are combined on the GPU, with 3 texture stages.
   0 = they are merged into the mesh, with 2 stages.  Torches then dim at
       night, but this avoids the third stage if it ever misbehaves.        */
#define LIGHT_COMBINER      1

/* --- rendering ----------------------------------------------------------- */
/* D3DTEXF_LINEAR keeps the soft v1.1 look.  D3DTEXF_POINT gives crisp
   pixels, like the original Craft.                                         */
#define ATLAS_MAGFILTER     D3DTEXF_LINEAR

/* Use multisampling only if this much memory is left after the device is
   created.  The world needs about 24 MB at view distance 3.               */
#define VIDEO_MIN_FREE      (30 * 1024 * 1024)

/* Mob skins: 1 = palettized (23 KB each), 0 = A8R8G8B8 (87 KB each).  Set
   this to 0 if mobs have the wrong colours.                               */
#define MOB_P8              1
#define MOBDEF_KEEP         6         /* species to keep in memory          */

/* --- feature flags ------------------------------------------------------- */
/* Runtime defaults -- can be toggled via settings menu.
   Compile-time values here are the startup defaults only.                */
#define SHOW_LIGHTS_DEFAULT     1
#define SHOW_PLANTS_DEFAULT     1
#define SHOW_CLOUDS_DEFAULT     1
#define SHOW_TREES_DEFAULT      1
#define SHOW_ITEM_DEFAULT       1
#define SHOW_CROSSHAIRS_DEFAULT 1
#define SHOW_WIREFRAME_DEFAULT  0
#define SHOW_INFO_TEXT_DEFAULT  DEBUG

   /* --- controller mappings ------------------------------------------------- */
   /*  Left  stick : move  (forward / back / strafe)                            */
   /*  Right stick : look  (yaw / pitch)                                        */
   /*                                                                            */
   /*  Raw hex values mirror BTN_* in input.h.  If input.h changes,            */
   /*  update these to match.                                                    */

#define CRAFT_BTN_JUMP          0x1000  /* BTN_A      - jump / ascend fly   */
#define CRAFT_BTN_FLY           0x2000  /* BTN_B      - toggle fly mode     */
#define CRAFT_BTN_BREAK         0x0400  /* BTN_LTRIG  - break block         */
#define CRAFT_BTN_PLACE         0x0800  /* BTN_RTRIG  - place block         */
#define CRAFT_BTN_ITEM_NEXT     0x0008  /* BTN_DPAD_RIGHT - cycle item fwd  */
#define CRAFT_BTN_ITEM_PREV     0x0004  /* BTN_DPAD_LEFT  - cycle item back */
#define CRAFT_BTN_DESCEND       0x0040  /* BTN_LTHUMB - descend in fly mode */
#define CRAFT_BTN_ZOOM          0x0080  /* BTN_RTHUMB - zoom view           */
#define CRAFT_BTN_ORTHO         0x0200  /* BTN_WHITE  - ortho view toggle   */
#define CRAFT_BTN_INFO          0x0020  /* BTN_BACK   - toggle info overlay */

/* --- look sensitivity ---------------------------------------------------- */
#define LOOK_SPEED_X        0.003f    /* right stick yaw   scale            */
#define LOOK_SPEED_Y        0.003f    /* right stick pitch scale            */
#define MOVE_SPEED          5.0f      /* player walk speed (blocks/sec)     */
#define FLY_SPEED           10.0f     /* player fly speed  (blocks/sec)     */
#define ZOOM_FOV            15.0f     /* FOV in degrees when zoomed         */
#define NORMAL_FOV          65.0f     /* FOV in degrees normal view         */

#endif /* _config_h_ */