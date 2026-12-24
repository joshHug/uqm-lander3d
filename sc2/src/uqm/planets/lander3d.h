/* Added 2026-12-24 by Josh Hug (with Claude) as part of a modified version of
 * The Ur-Quan Masters. */

/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

/* First-person 3D planet lander view.
 *
 * The planet-side simulation in lander.c is left in charge of everything
 * that matters to the game. Each simulation tick it publishes a snapshot
 * (L3D_State); the renderer interpolates between snapshots and draws the
 * full window at display rate using its own OpenGL context.
 *
 * This header is free of UQM types on purpose, so that the renderer can be
 * exercised by a standalone test program.
 */

#ifndef UQM_PLANETS_LANDER3D_H_
#define UQM_PLANETS_LANDER3D_H_

#if defined(__cplusplus)
extern "C" {
#endif

#define L3D_MAX_OBJECTS 200
#define L3D_NUM_CREATURES 26

enum
{
	L3D_DESCENT = 0,
	L3D_SURFACE,
	L3D_ASCENT
};

/* L3D_Object.kind */
enum
{
	L3D_OBJ_MINERAL = 0, /* sub: element category, size: 0..2 */
	L3D_OBJ_CREATURE,    /* sub: index in CreatureData[] */
	L3D_OBJ_CANISTER,
	L3D_OBJ_ENERGY,      /* sub: L3D_EN_xxx */
	L3D_OBJ_BOLT,
	L3D_OBJ_LIGHTNING,
	L3D_OBJ_QUAKE,
	L3D_OBJ_LAVA,
	L3D_OBJ_EXPLOSION
};

enum
{
	L3D_EN_RUINS = 0,
	L3D_EN_AQUAHELIX,
	L3D_EN_BURVIXCASTER,
	L3D_EN_EGGCASE,
	L3D_EN_FWIFFO,
	L3D_EN_MAIDENS,
	L3D_EN_MOONBASE,
	L3D_EN_SUNDEVICE,
	L3D_EN_SYREENVAULT,
	L3D_EN_TAALODEVICE,
	L3D_EN_UMGAHCASTER,
	L3D_EN_URQUANWRECK,
	L3D_EN_UTWIGBOMB,

	L3D_NUM_ENERGY
};

/* L3D_Planet.liquid */
enum
{
	L3D_LIQ_NONE = 0,
	L3D_LIQ_WATER,
	L3D_LIQ_ACID,
	L3D_LIQ_OIL,
	L3D_LIQ_LAVA
};

typedef struct
{
	unsigned id;
	short kind;
	short sub;
	short size;
	short scanned;      /* shows up on the planet map */
	short hit;          /* 0..6, being-hit flash */
	short moving;
	float x, y;         /* surface coordinates */
	float heading;      /* radians, 0 = north, clockwise */
	float t;            /* 0..1 progress for finite-life effects */
} L3D_Object;

typedef struct
{
	int phase;
	float phase_t;      /* 0..1 for descent and ascent */
	float x, y;
	float heading;
	float speed;        /* surface units per second, signed */
	int crew, max_crew;
	int minerals, max_minerals;
	int bio, max_bio;
	int amounts[8];
	int shields;        /* bit per hazard, as in LANDER_SHIELDS */
	int damage;         /* 6..0 countdown */
	int shield_hit;
	int dead;
	int fire_ready;
	int text_id;        /* changes with each pickup */
	char text[64];
	int num_objects;
	L3D_Object objects[L3D_MAX_OBJECTS];
} L3D_State;

typedef struct
{
	int width, height;             /* surface size, e.g. 968x300 */
	const signed char *elevation;  /* width * height */
	const unsigned char *rgba;     /* width * height * 4 */
	unsigned seed;
	int liquid;
	int cratered;
	float temperature;             /* Celsius */
	float atmosphere;              /* 0 none, 1 Earth-like, 4 very thick */
	float weather, tectonics;      /* 0..7 */
	float gravity;                 /* percent of Earth's */
	float sun_color[3];
	char name[64];
	int creatures[3];              /* types present, -1 for none */
	int energy;                    /* L3D_EN_xxx or -1 */
} L3D_Planet;

/* ---- Game thread ---- */
int L3D_Enabled (void);            /* user wants it and it works */
int L3D_Wanted (void);             /* user wants it */
int L3D_Ready (void);              /* there is something to see */
void L3D_SetEnabled (int on);
void L3D_Begin (const L3D_Planet *planet);
void L3D_Update (const L3D_State *state);
void L3D_End (void);
/* Show a region of the regular 320x240 screen on top of the 3D view */
void L3D_SetOverlay (int x, int y, int w, int h);
void L3D_ClearOverlay (void);

/* ---- Graphics (main) thread ---- */
int L3D_IsActive (void);
int L3D_GetOverlay (int rect[4]);
/* Renders a frame. Returns bottom-up BGRA pixels, or NULL if there is
 * nothing to show (yet). The result stays valid until the next call. */
const void *L3D_RenderFrame (int out_w, int out_h, double now,
		int *w, int *h);
void L3D_Shutdown (void);

/* ---- Models (lander3d_models.c) ---- */
typedef struct
{
	float pos[3];
	float nrm[3];
	unsigned char col[4];
	unsigned char mat[4];  /* gloss, metal, emissive, grain */
} L3D_Vertex;

enum
{
	L3D_ANIM_NONE = 0,
	L3D_ANIM_SWING,  /* rotate about axis through pivot */
	L3D_ANIM_WALK,   /* same, but only while moving */
	L3D_ANIM_BOB,    /* move along axis */
	L3D_ANIM_HOP,    /* move along axis, |sin| */
	L3D_ANIM_SPIN,   /* continuous rotation */
	L3D_ANIM_PULSE,  /* scale about pivot */
	L3D_ANIM_ORBIT   /* circle around the axis, amp = radius */
};

typedef struct
{
	int mode;
	float pivot[3];
	float axis[3];
	float amp, freq, phase;
} L3D_Anim;

typedef struct
{
	L3D_Vertex *verts;
	unsigned *indices;
	int num_verts, num_indices;
	L3D_Anim anim;
} L3D_Part;

#define L3D_MAX_PARTS 24
typedef struct
{
	int num_parts;
	L3D_Part parts[L3D_MAX_PARTS];
	L3D_Anim root;
	float radius;           /* for the blob shadow and radar */
	float glow[4];          /* light colour and height; 0 for none */
} L3D_Model;

L3D_Model *L3D_BuildCreature (int type);
L3D_Model *L3D_BuildEnergy (int type);
L3D_Model *L3D_BuildMineral (int category, int size);
L3D_Model *L3D_BuildCanister (void);
L3D_Model *L3D_BuildRock (int variant);
void L3D_FreeModel (L3D_Model *model);

#if defined(__cplusplus)
}
#endif

#endif /* UQM_PLANETS_LANDER3D_H_ */
