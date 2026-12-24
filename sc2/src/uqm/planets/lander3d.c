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

/* First-person 3D planet lander view; see lander3d.h for an overview.
 *
 * The scene is rendered with OpenGL 4.1 into an offscreen buffer, on a
 * context that belongs to a hidden window, and handed back as pixels. That
 * keeps it independent of whichever SDL_Renderer backend shows the game.
 */

#include "lander3d.h"

#include "port.h"
#include SDL_INCLUDE(SDL.h)

#if SDL_MAJOR_VERSION > 1

#include SDL_INCLUDE(SDL_opengl.h)
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "lander3d_shaders.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define PIf 3.14159265f

/* ------------------------------ GL loading ----------------------------- */

#define GLFUNCS(X) \
	X(void, ActiveTexture, (GLenum)) \
	X(void, AttachShader, (GLuint, GLuint)) \
	X(void, BindBuffer, (GLenum, GLuint)) \
	X(void, BindBufferBase, (GLenum, GLuint, GLuint)) \
	X(void, BindFramebuffer, (GLenum, GLuint)) \
	X(void, BindRenderbuffer, (GLenum, GLuint)) \
	X(void, BindTexture, (GLenum, GLuint)) \
	X(void, BindVertexArray, (GLuint)) \
	X(void, BlendFunc, (GLenum, GLenum)) \
	X(void, BlitFramebuffer, (GLint, GLint, GLint, GLint, GLint, GLint, \
			GLint, GLint, GLbitfield, GLenum)) \
	X(void, BufferData, (GLenum, GLsizeiptr, const void *, GLenum)) \
	X(void, BufferSubData, (GLenum, GLintptr, GLsizeiptr, const void *)) \
	X(GLenum, CheckFramebufferStatus, (GLenum)) \
	X(void, Clear, (GLbitfield)) \
	X(void, ClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
	X(void, ColorMask, (GLboolean, GLboolean, GLboolean, GLboolean)) \
	X(void, CompileShader, (GLuint)) \
	X(GLuint, CreateProgram, (void)) \
	X(GLuint, CreateShader, (GLenum)) \
	X(void, CullFace, (GLenum)) \
	X(void, DeleteBuffers, (GLsizei, const GLuint *)) \
	X(void, DeleteFramebuffers, (GLsizei, const GLuint *)) \
	X(void, DeleteRenderbuffers, (GLsizei, const GLuint *)) \
	X(void, DeleteShader, (GLuint)) \
	X(void, DeleteTextures, (GLsizei, const GLuint *)) \
	X(void, DepthFunc, (GLenum)) \
	X(void, DepthMask, (GLboolean)) \
	X(void, Disable, (GLenum)) \
	X(void, DrawArrays, (GLenum, GLint, GLsizei)) \
	X(void, DrawBuffer, (GLenum)) \
	X(void, DrawElements, (GLenum, GLsizei, GLenum, const void *)) \
	X(void, DrawElementsInstanced, (GLenum, GLsizei, GLenum, const void *, \
			GLsizei)) \
	X(void, Enable, (GLenum)) \
	X(void, EnableVertexAttribArray, (GLuint)) \
	X(void, Finish, (void)) \
	X(void, FramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint)) \
	X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) \
	X(void, GenBuffers, (GLsizei, GLuint *)) \
	X(void, GenFramebuffers, (GLsizei, GLuint *)) \
	X(void, GenRenderbuffers, (GLsizei, GLuint *)) \
	X(void, GenTextures, (GLsizei, GLuint *)) \
	X(void, GenVertexArrays, (GLsizei, GLuint *)) \
	X(void, GenerateMipmap, (GLenum)) \
	X(GLenum, GetError, (void)) \
	X(void, GetFloatv, (GLenum, GLfloat *)) \
	X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei *, char *)) \
	X(void, GetProgramiv, (GLuint, GLenum, GLint *)) \
	X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei *, char *)) \
	X(void, GetShaderiv, (GLuint, GLenum, GLint *)) \
	X(const GLubyte *, GetString, (GLenum)) \
	X(GLuint, GetUniformBlockIndex, (GLuint, const char *)) \
	X(GLint, GetUniformLocation, (GLuint, const char *)) \
	X(void, LinkProgram, (GLuint)) \
	X(void *, MapBufferRange, (GLenum, GLintptr, GLsizeiptr, GLbitfield)) \
	X(void, PixelStorei, (GLenum, GLint)) \
	X(void, PolygonOffset, (GLfloat, GLfloat)) \
	X(void, ReadBuffer, (GLenum)) \
	X(void, ReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, \
			void *)) \
	X(void, RenderbufferStorageMultisample, (GLenum, GLsizei, GLenum, \
			GLsizei, GLsizei)) \
	X(void, ShaderSource, (GLuint, GLsizei, const char *const *, \
			const GLint *)) \
	X(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, \
			GLenum, GLenum, const void *)) \
	X(void, TexParameterf, (GLenum, GLenum, GLfloat)) \
	X(void, TexParameteri, (GLenum, GLenum, GLint)) \
	X(void, Uniform1f, (GLint, GLfloat)) \
	X(void, Uniform1i, (GLint, GLint)) \
	X(void, Uniform2f, (GLint, GLfloat, GLfloat)) \
	X(void, Uniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat)) \
	X(void, UniformBlockBinding, (GLuint, GLuint, GLuint)) \
	X(void, UniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat *)) \
	X(GLboolean, UnmapBuffer, (GLenum)) \
	X(void, UseProgram, (GLuint)) \
	X(void, VertexAttribDivisor, (GLuint, GLuint)) \
	X(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, \
			GLsizei, const void *)) \
	X(void, Viewport, (GLint, GLint, GLsizei, GLsizei))

#define X(ret, name, args) typedef ret (APIENTRY *PFN_##name) args;
GLFUNCS(X)
#undef X
static struct
{
#define X(ret, name, args) PFN_##name name;
	GLFUNCS(X)
#undef X
} G;

/* ------------------------------- Shared -------------------------------- */

static SDL_mutex *lock;
static SDL_atomic_t active;
static SDL_atomic_t enabled = {1};
static SDL_atomic_t broken;
static SDL_atomic_t ready;

static L3D_Planet planet;
static signed char *planetElev;
static unsigned char *planetRGBA;
static int planetSerial;          /* bumped for every landing */

static L3D_State snap[2];         /* previous and latest */
static double snapTime[2];
static int numSnaps;

static int overlayOn;
static int overlay[4];

static L3D_Model *creatureModel[L3D_NUM_CREATURES];
static L3D_Model *energyModel[L3D_NUM_ENERGY];
static L3D_Model *mineralModel[8][3];
static L3D_Model *canisterModel;
static L3D_Model *rockModel[4];

static double
nowSeconds (void)
{
	return (double) SDL_GetPerformanceCounter ()
			/ (double) SDL_GetPerformanceFrequency ();
}

int
L3D_Enabled (void)
{
	return SDL_AtomicGet (&enabled) && !SDL_AtomicGet (&broken);
}

int
L3D_Wanted (void)
{
	return SDL_AtomicGet (&enabled);
}

int
L3D_Ready (void)
{
	return SDL_AtomicGet (&ready);
}

void
L3D_SetEnabled (int on)
{
	SDL_AtomicSet (&enabled, on ? 1 : 0);
}

int
L3D_IsActive (void)
{
	return SDL_AtomicGet (&active) && L3D_Enabled ();
}

void
L3D_Begin (const L3D_Planet *p)
{
	size_t n = (size_t) p->width * p->height;
	signed char *e = malloc (n);
	unsigned char *c = malloc (n * 4);
	int i, j;

	if (!lock)
		lock = SDL_CreateMutex ();

	/* Sculpt whatever is needed here and has not been used before */
	for (i = 0; i < 3; ++i)
		if (p->creatures[i] >= 0 && p->creatures[i] < L3D_NUM_CREATURES
				&& !creatureModel[p->creatures[i]])
			creatureModel[p->creatures[i]] =
					L3D_BuildCreature (p->creatures[i]);
	if (p->energy >= 0 && p->energy < L3D_NUM_ENERGY
			&& !energyModel[p->energy])
		energyModel[p->energy] = L3D_BuildEnergy (p->energy);
	if (!canisterModel)
	{
		canisterModel = L3D_BuildCanister ();
		for (i = 0; i < 8; ++i)
			for (j = 0; j < 3; ++j)
				mineralModel[i][j] = L3D_BuildMineral (i, j);
		for (i = 0; i < 4; ++i)
			rockModel[i] = L3D_BuildRock (i);
	}

	memcpy (e, p->elevation, n);
	memcpy (c, p->rgba, n * 4);

	SDL_LockMutex (lock);
	free (planetElev);
	free (planetRGBA);
	planet = *p;
	planet.elevation = planetElev = e;
	planet.rgba = planetRGBA = c;
	++planetSerial;
	numSnaps = 0;
	overlayOn = 0;
	SDL_UnlockMutex (lock);
	SDL_AtomicSet (&ready, 0);
	SDL_AtomicSet (&active, 1);
}

void
L3D_Update (const L3D_State *s)
{
	if (!SDL_AtomicGet (&active))
		return;
	SDL_LockMutex (lock);
	snap[0] = snap[1];
	snapTime[0] = snapTime[1];
	snap[1] = *s;
	snapTime[1] = nowSeconds ();
	if (numSnaps == 0)
	{
		snap[0] = snap[1];
		snapTime[0] = snapTime[1] - 0.03;
	}
	if (numSnaps < 2)
		++numSnaps;
	SDL_UnlockMutex (lock);
}

void
L3D_End (void)
{
	SDL_AtomicSet (&active, 0);
}

void
L3D_SetOverlay (int x, int y, int w, int h)
{
	if (!lock)
		return;
	SDL_LockMutex (lock);
	overlay[0] = x; overlay[1] = y; overlay[2] = w; overlay[3] = h;
	overlayOn = 1;
	SDL_UnlockMutex (lock);
}

void
L3D_ClearOverlay (void)
{
	overlayOn = 0;
}

int
L3D_GetOverlay (int r[4])
{
	int on;
	if (!lock)
		return 0;
	SDL_LockMutex (lock);
	on = overlayOn;
	memcpy (r, overlay, sizeof (overlay));
	SDL_UnlockMutex (lock);
	return on;
}

/* --------------------------------- Math -------------------------------- */

typedef struct { float m[16]; } M4;   /* column-major */

static float clampf (float x, float a, float b)
{
	return x < a ? a : x > b ? b : x;
}
static float mixf (float a, float b, float t) { return a + (b - a) * t; }
static float smooth (float a, float b, float x)
{
	float t = clampf ((x - a) / (b - a), 0, 1);
	return t * t * (3 - 2 * t);
}
static float approach (float a, float b, float rate, float dt)
{
	return a + (b - a) * (1 - expf (-rate * dt));
}
static float wrapAngle (float a)
{
	while (a > PIf) a -= 2 * PIf;
	while (a < -PIf) a += 2 * PIf;
	return a;
}

static M4
m4Ident (void)
{
	M4 r;
	memset (&r, 0, sizeof (r));
	r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1;
	return r;
}
static M4
m4Mul (M4 a, M4 b)
{
	M4 r;
	int i, j;
	for (i = 0; i < 4; ++i)
		for (j = 0; j < 4; ++j)
			r.m[i * 4 + j] = a.m[j] * b.m[i * 4]
					+ a.m[4 + j] * b.m[i * 4 + 1]
					+ a.m[8 + j] * b.m[i * 4 + 2]
					+ a.m[12 + j] * b.m[i * 4 + 3];
	return r;
}
static M4
m4Translate (float x, float y, float z)
{
	M4 r = m4Ident ();
	r.m[12] = x; r.m[13] = y; r.m[14] = z;
	return r;
}
static M4
m4Rotate (float a, float x, float y, float z)
{
	M4 r = m4Ident ();
	float c = cosf (a), s = sinf (a), t = 1 - c;
	r.m[0] = t*x*x + c;   r.m[4] = t*x*y - s*z; r.m[8]  = t*x*z + s*y;
	r.m[1] = t*x*y + s*z; r.m[5] = t*y*y + c;   r.m[9]  = t*y*z - s*x;
	r.m[2] = t*x*z - s*y; r.m[6] = t*y*z + s*x; r.m[10] = t*z*z + c;
	return r;
}
static M4
m4Scale (float x, float y, float z)
{
	M4 r = m4Ident ();
	r.m[0] = x; r.m[5] = y; r.m[10] = z;
	return r;
}
static M4
m4Persp (float fovy, float aspect, float n, float f)
{
	M4 r;
	float t = 1 / tanf (fovy / 2);
	memset (&r, 0, sizeof (r));
	r.m[0] = t / aspect; r.m[5] = t;
	r.m[10] = (f + n) / (n - f); r.m[11] = -1;
	r.m[14] = 2 * f * n / (n - f);
	return r;
}
static M4
m4Inverse (M4 a)
{
	M4 r;
	float *m = a.m, inv[16], det;
	int i;
	inv[0] = m[5]*m[10]*m[15]-m[5]*m[11]*m[14]-m[9]*m[6]*m[15]+m[9]*m[7]*m[14]+m[13]*m[6]*m[11]-m[13]*m[7]*m[10];
	inv[4] = -m[4]*m[10]*m[15]+m[4]*m[11]*m[14]+m[8]*m[6]*m[15]-m[8]*m[7]*m[14]-m[12]*m[6]*m[11]+m[12]*m[7]*m[10];
	inv[8] = m[4]*m[9]*m[15]-m[4]*m[11]*m[13]-m[8]*m[5]*m[15]+m[8]*m[7]*m[13]+m[12]*m[5]*m[11]-m[12]*m[7]*m[9];
	inv[12] = -m[4]*m[9]*m[14]+m[4]*m[10]*m[13]+m[8]*m[5]*m[14]-m[8]*m[6]*m[13]-m[12]*m[5]*m[10]+m[12]*m[6]*m[9];
	inv[1] = -m[1]*m[10]*m[15]+m[1]*m[11]*m[14]+m[9]*m[2]*m[15]-m[9]*m[3]*m[14]-m[13]*m[2]*m[11]+m[13]*m[3]*m[10];
	inv[5] = m[0]*m[10]*m[15]-m[0]*m[11]*m[14]-m[8]*m[2]*m[15]+m[8]*m[3]*m[14]+m[12]*m[2]*m[11]-m[12]*m[3]*m[10];
	inv[9] = -m[0]*m[9]*m[15]+m[0]*m[11]*m[13]+m[8]*m[1]*m[15]-m[8]*m[3]*m[13]-m[12]*m[1]*m[11]+m[12]*m[3]*m[9];
	inv[13] = m[0]*m[9]*m[14]-m[0]*m[10]*m[13]-m[8]*m[1]*m[14]+m[8]*m[2]*m[13]+m[12]*m[1]*m[10]-m[12]*m[2]*m[9];
	inv[2] = m[1]*m[6]*m[15]-m[1]*m[7]*m[14]-m[5]*m[2]*m[15]+m[5]*m[3]*m[14]+m[13]*m[2]*m[7]-m[13]*m[3]*m[6];
	inv[6] = -m[0]*m[6]*m[15]+m[0]*m[7]*m[14]+m[4]*m[2]*m[15]-m[4]*m[3]*m[14]-m[12]*m[2]*m[7]+m[12]*m[3]*m[6];
	inv[10] = m[0]*m[5]*m[15]-m[0]*m[7]*m[13]-m[4]*m[1]*m[15]+m[4]*m[3]*m[13]+m[12]*m[1]*m[7]-m[12]*m[3]*m[5];
	inv[14] = -m[0]*m[5]*m[14]+m[0]*m[6]*m[13]+m[4]*m[1]*m[14]-m[4]*m[2]*m[13]-m[12]*m[1]*m[6]+m[12]*m[2]*m[5];
	inv[3] = -m[1]*m[6]*m[11]+m[1]*m[7]*m[10]+m[5]*m[2]*m[11]-m[5]*m[3]*m[10]-m[9]*m[2]*m[7]+m[9]*m[3]*m[6];
	inv[7] = m[0]*m[6]*m[11]-m[0]*m[7]*m[10]-m[4]*m[2]*m[11]+m[4]*m[3]*m[10]+m[8]*m[2]*m[7]-m[8]*m[3]*m[6];
	inv[11] = -m[0]*m[5]*m[11]+m[0]*m[7]*m[9]+m[4]*m[1]*m[11]-m[4]*m[3]*m[9]-m[8]*m[1]*m[7]+m[8]*m[3]*m[5];
	inv[15] = m[0]*m[5]*m[10]-m[0]*m[6]*m[9]-m[4]*m[1]*m[10]+m[4]*m[2]*m[9]+m[8]*m[1]*m[6]-m[8]*m[2]*m[5];
	det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
	det = det != 0 ? 1 / det : 0;
	for (i = 0; i < 16; ++i)
		r.m[i] = inv[i] * det;
	return r;
}

/* ------------------------------ GL objects ----------------------------- */

typedef struct
{
	float vp[16], invVP[16], shadowVP[16];
	float cam[4], world[4], sun[4], sunCol[4], zenith[4], horizon[4];
	float amb[4], liq[4], misc[4];
	float quake[4][4], lightPos[8][4], lightCol[8][4];
} FrameU;

static SDL_Window *glWindow;
static SDL_GLContext glContext;
static GLuint prNoise, prHeight, prNormal, prTerrain, prSky, prObject;
static GLuint prShadow, prPart, prDown, prUp, prFinal, prHud;
static GLuint vaoEmpty, vaoGrid, vboGrid, iboGrid;
static GLuint vaoPart, vboPart, vaoHud, vboHud, uboFrame, vboRocks;
static int gridIndices;
static GLuint texNoise, texHeight, texNormal, texColor, texElev, texShadow, texLand;
static GLuint fboBake, fboShadow;
static GLuint fboMS, rbColorMS, rbDepthMS, fboHDR, texHDR, fboLDR, texLDR;
#define NUM_BLOOM 7
static GLuint fboBloom[NUM_BLOOM], texBloom[NUM_BLOOM];
static int bloomW[NUM_BLOOM], bloomH[NUM_BLOOM];
static GLuint pbo[3];
static int pboFilled, pboIndex;
static int bufW, bufH, msaa;
static unsigned char *outPixels;
static int outW, outH;
static double lastFrame;
static float renderScale = 1.0f;
static float avgFrameMs = 8.0f;

#define SHADOW_SIZE 2048
#define GRID_N 192        /* cells per side of a terrain level */
#define GRID_BASE 0.5f
#define GRID_LEVELS 5
#define HSCALE 4          /* height texels per surface unit */

static float *heights;    /* CPU copy of the height map */
static int hmW, hmH;
static int bakedSerial;

typedef struct { GLuint vao, vbo, ibo; int count; } GPUPart;
typedef struct { int ready; GPUPart part[L3D_MAX_PARTS]; } GPUModel;
static GPUModel gCreature[L3D_NUM_CREATURES], gEnergy[L3D_NUM_ENERGY];
static GPUModel gMineral[8][3], gCanister, gRock[4];

static GLuint
compile (GLenum type, const char *const *src, int n, const char *name)
{
	GLuint s = G.CreateShader (type);
	GLint ok = 0;
	G.ShaderSource (s, n, src, NULL);
	G.CompileShader (s);
	G.GetShaderiv (s, GL_COMPILE_STATUS, &ok);
	if (!ok)
	{
		char log[2048];
		G.GetShaderInfoLog (s, sizeof (log), NULL, log);
		fprintf (stderr, "lander3d: shader %s: %s\n", name, log);
		SDL_AtomicSet (&broken, 1);
	}
	return s;
}

static void
setSampler (GLuint p, const char *name, int unit)
{
	GLint l = G.GetUniformLocation (p, name);
	if (l >= 0)
		G.Uniform1i (l, unit);
}

/* parts: up to 4 vertex and 5 fragment sources, NULL-terminated each */
static GLuint
program (const char *name, const char *const *vs, const char *const *fs)
{
	const char *v[8], *f[8];
	int nv = 0, nf = 0;
	GLuint p, a, b, block;
	GLint ok = 0;

	v[nv++] = f[nf++] = glslHeader;
	while (*vs)
		v[nv++] = *vs++;
	while (*fs)
		f[nf++] = *fs++;
	a = compile (GL_VERTEX_SHADER, v, nv, name);
	b = compile (GL_FRAGMENT_SHADER, f, nf, name);
	p = G.CreateProgram ();
	G.AttachShader (p, a);
	G.AttachShader (p, b);
	G.LinkProgram (p);
	G.GetProgramiv (p, GL_LINK_STATUS, &ok);
	if (!ok)
	{
		char log[2048];
		G.GetProgramInfoLog (p, sizeof (log), NULL, log);
		fprintf (stderr, "lander3d: program %s: %s\n", name, log);
		SDL_AtomicSet (&broken, 1);
	}
	G.DeleteShader (a);
	G.DeleteShader (b);
	block = G.GetUniformBlockIndex (p, "Frame");
	if (block != GL_INVALID_INDEX)
		G.UniformBlockBinding (p, block, 0);

	/* fixed texture units */
	G.UseProgram (p);
	setSampler (p, "uNoise", 0);
	setSampler (p, "uNormal", 1);
	setSampler (p, "uShadow", 2);
	setSampler (p, "uColor", 3);
	setSampler (p, "uHeight", 4);
	setSampler (p, "uLand", 9);
	setSampler (p, "uElev", 5);
	setSampler (p, "uSrc", 6);
	setSampler (p, "uScene", 6);
	setSampler (p, "uBloom", 7);
	setSampler (p, "uSoft", 8);
	return p;
}

#define SRC(...) (const char *const[]) {__VA_ARGS__, NULL}

static void
bindTex (int unit, GLuint t)
{
	G.ActiveTexture (GL_TEXTURE0 + unit);
	G.BindTexture (GL_TEXTURE_2D, t);
}

static GLuint
makeTex (GLenum ifmt, int w, int h, GLenum fmt, GLenum type,
		const void *data, GLenum minf, GLenum magf, GLenum wrapS, GLenum wrapT)
{
	GLuint t;
	G.GenTextures (1, &t);
	bindTex (15, t);
	G.TexImage2D (GL_TEXTURE_2D, 0, ifmt, w, h, 0, fmt, type, data);
	G.TexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minf);
	G.TexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magf);
	G.TexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapS);
	G.TexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapT);
	return t;
}

static void
fullscreen (void)
{
	G.BindVertexArray (vaoEmpty);
	G.DrawArrays (GL_TRIANGLES, 0, 3);
}

static void
mipsAndAniso (GLuint t)
{
	bindTex (15, t);
	G.GenerateMipmap (GL_TEXTURE_2D);
	G.TexParameterf (GL_TEXTURE_2D, 0x84FE /* MAX_ANISOTROPY */, 8.0f);
	G.GetError ();
}

static int
initGL (void)
{
	SDL_Window *oldWin = SDL_GL_GetCurrentWindow ();
	int i, x, y, n = 0;
	float *gv;
	unsigned *gi;

	SDL_GL_SetAttribute (SDL_GL_CONTEXT_MAJOR_VERSION, 4);
	SDL_GL_SetAttribute (SDL_GL_CONTEXT_MINOR_VERSION, 1);
	SDL_GL_SetAttribute (SDL_GL_CONTEXT_PROFILE_MASK,
			SDL_GL_CONTEXT_PROFILE_CORE);
	(void) oldWin;
	glWindow = SDL_CreateWindow ("uqm-3d", 0, 0, 64, 64,
			SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
	if (glWindow)
		glContext = SDL_GL_CreateContext (glWindow);
	SDL_GL_ResetAttributes ();
	if (!glContext)
	{
		fprintf (stderr, "lander3d: no OpenGL 4.1: %s\n", SDL_GetError ());
		return 0;
	}
	SDL_GL_MakeCurrent (glWindow, glContext);
#define X(ret, name, args) \
	G.name = (PFN_##name) SDL_GL_GetProcAddress ("gl" #name); \
	if (!G.name) \
	{ \
		fprintf (stderr, "lander3d: missing gl" #name "\n"); \
		return 0; \
	}
	GLFUNCS(X)
#undef X
	fprintf (stderr, "lander3d: %s\n", (const char *) G.GetString (GL_RENDERER));

	prNoise = program ("noise", SRC (vsFull), SRC (glslPNoise, fsNoise));
	prHeight = program ("height", SRC (vsFull), SRC (glslPNoise, fsHeight));
	prNormal = program ("normal", SRC (vsFull), SRC (fsNormal));
	prTerrain = program ("terrain", SRC (glslFrame, vsTerrain),
			SRC (glslFrame, glslSky, glslLight, fsTerrain));
	prSky = program ("sky", SRC (glslFrame, vsSky),
			SRC (glslFrame, glslSky, fsSky));
	prObject = program ("object", SRC (glslFrame, vsObject),
			SRC (glslFrame, glslSky, glslLight, fsObject));
	prShadow = program ("shadow", SRC (glslFrame, vsObject), SRC (fsShadow));
	prPart = program ("particles", SRC (glslFrame, vsPart),
			SRC (glslFrame, glslSky, fsPart));
	prDown = program ("down", SRC (vsFull), SRC (fsDown));
	prUp = program ("up", SRC (vsFull), SRC (fsUp));
	prFinal = program ("final", SRC (vsFull), SRC (fsFinal));
	prHud = program ("hud", SRC (vsHud), SRC (fsHud));
	if (SDL_AtomicGet (&broken))
		return 0;

	G.GenVertexArrays (1, &vaoEmpty);
	G.GenBuffers (1, &uboFrame);
	G.BindBuffer (GL_UNIFORM_BUFFER, uboFrame);
	G.BufferData (GL_UNIFORM_BUFFER, sizeof (FrameU), NULL, GL_STREAM_DRAW);
	G.BindBufferBase (GL_UNIFORM_BUFFER, 0, uboFrame);

	/* terrain grid */
	gv = malloc (sizeof (float) * 2 * (GRID_N + 1) * (GRID_N + 1));
	gi = malloc (sizeof (unsigned) * 6 * GRID_N * GRID_N);
	for (y = 0; y <= GRID_N; ++y)
		for (x = 0; x <= GRID_N; ++x)
		{
			gv[(y * (GRID_N + 1) + x) * 2] = (float) (x - GRID_N / 2);
			gv[(y * (GRID_N + 1) + x) * 2 + 1] = (float) (y - GRID_N / 2);
		}
	for (y = 0; y < GRID_N; ++y)
		for (x = 0; x < GRID_N; ++x)
		{
			unsigned a = y * (GRID_N + 1) + x, b = a + GRID_N + 1;
			gi[n++] = a; gi[n++] = b; gi[n++] = a + 1;
			gi[n++] = a + 1; gi[n++] = b; gi[n++] = b + 1;
		}
	gridIndices = n;
	G.GenVertexArrays (1, &vaoGrid);
	G.BindVertexArray (vaoGrid);
	G.GenBuffers (1, &vboGrid);
	G.BindBuffer (GL_ARRAY_BUFFER, vboGrid);
	G.BufferData (GL_ARRAY_BUFFER, sizeof (float) * 2 * (GRID_N + 1)
			* (GRID_N + 1), gv, GL_STATIC_DRAW);
	G.EnableVertexAttribArray (0);
	G.VertexAttribPointer (0, 2, GL_FLOAT, GL_FALSE, 0, NULL);
	G.GenBuffers (1, &iboGrid);
	G.BindBuffer (GL_ELEMENT_ARRAY_BUFFER, iboGrid);
	G.BufferData (GL_ELEMENT_ARRAY_BUFFER, sizeof (unsigned) * n, gi,
			GL_STATIC_DRAW);
	free (gv);
	free (gi);

	/* particles: 3 vec4; HUD: vec2, 2 vec4 */
	G.GenVertexArrays (1, &vaoPart);
	G.BindVertexArray (vaoPart);
	G.GenBuffers (1, &vboPart);
	G.BindBuffer (GL_ARRAY_BUFFER, vboPart);
	for (i = 0; i < 3; ++i)
	{
		G.EnableVertexAttribArray (i);
		G.VertexAttribPointer (i, 4, GL_FLOAT, GL_FALSE, 48,
				(const void *) (size_t) (i * 16));
	}
	G.GenVertexArrays (1, &vaoHud);
	G.BindVertexArray (vaoHud);
	G.GenBuffers (1, &vboHud);
	G.BindBuffer (GL_ARRAY_BUFFER, vboHud);
	for (i = 0; i < 3; ++i)
	{
		G.EnableVertexAttribArray (i);
		G.VertexAttribPointer (i, i ? 4 : 2, GL_FLOAT, GL_FALSE, 40,
				(const void *) (size_t) (i ? i * 16 - 8 : 0));
	}
	G.GenBuffers (1, &vboRocks);

	/* noise */
	G.GenFramebuffers (1, &fboBake);
	texNoise = makeTex (GL_RGBA16F, 1024, 1024, GL_RGBA, GL_FLOAT, NULL,
			GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_REPEAT, GL_REPEAT);
	G.BindFramebuffer (GL_FRAMEBUFFER, fboBake);
	G.FramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			GL_TEXTURE_2D, texNoise, 0);
	G.Viewport (0, 0, 1024, 1024);
	G.UseProgram (prNoise);
	G.Uniform1f (G.GetUniformLocation (prNoise, "uSeed"), 3.0f);
	fullscreen ();
	mipsAndAniso (texNoise);

	/* shadow map */
	texShadow = makeTex (GL_DEPTH_COMPONENT32F, SHADOW_SIZE, SHADOW_SIZE,
			GL_DEPTH_COMPONENT, GL_FLOAT, NULL, GL_LINEAR, GL_LINEAR,
			GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE);
	G.TexParameteri (GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE,
			GL_COMPARE_REF_TO_TEXTURE);
	G.TexParameteri (GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
	G.GenFramebuffers (1, &fboShadow);
	G.BindFramebuffer (GL_FRAMEBUFFER, fboShadow);
	G.FramebufferTexture2D (GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
			GL_TEXTURE_2D, texShadow, 0);
	G.DrawBuffer (GL_NONE);
	G.ReadBuffer (GL_NONE);

	G.GenBuffers (3, pbo);
	return 1;
}

static void
colorTarget (GLuint *fbo, GLuint *tex, GLenum ifmt, int w, int h)
{
	if (*fbo)
	{
		G.DeleteFramebuffers (1, fbo);
		G.DeleteTextures (1, tex);
	}
	*tex = makeTex (ifmt, w, h, GL_RGBA, GL_FLOAT, NULL, GL_LINEAR,
			GL_LINEAR, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE);
	G.GenFramebuffers (1, fbo);
	G.BindFramebuffer (GL_FRAMEBUFFER, *fbo);
	G.FramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			GL_TEXTURE_2D, *tex, 0);
}

static void
resizeBuffers (int w, int h)
{
	int i;

	if (w == bufW && h == bufH)
		return;
	bufW = w;
	bufH = h;
	msaa = 4;
	if (fboMS)
	{
		G.DeleteFramebuffers (1, &fboMS);
		G.DeleteRenderbuffers (1, &rbColorMS);
		G.DeleteRenderbuffers (1, &rbDepthMS);
	}
	G.GenFramebuffers (1, &fboMS);
	G.BindFramebuffer (GL_FRAMEBUFFER, fboMS);
	G.GenRenderbuffers (1, &rbColorMS);
	G.BindRenderbuffer (GL_RENDERBUFFER, rbColorMS);
	G.RenderbufferStorageMultisample (GL_RENDERBUFFER, msaa, GL_RGBA16F, w, h);
	G.FramebufferRenderbuffer (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			GL_RENDERBUFFER, rbColorMS);
	G.GenRenderbuffers (1, &rbDepthMS);
	G.BindRenderbuffer (GL_RENDERBUFFER, rbDepthMS);
	G.RenderbufferStorageMultisample (GL_RENDERBUFFER, msaa,
			GL_DEPTH_COMPONENT32F, w, h);
	G.FramebufferRenderbuffer (GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
			GL_RENDERBUFFER, rbDepthMS);
	if (G.CheckFramebufferStatus (GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
	{
		fprintf (stderr, "lander3d: framebuffer incomplete\n");
		SDL_AtomicSet (&broken, 1);
	}
	colorTarget (&fboHDR, &texHDR, GL_RGBA16F, w, h);
	colorTarget (&fboLDR, &texLDR, GL_RGBA8, w, h);
	for (i = 0; i < NUM_BLOOM; ++i)
	{
		bloomW[i] = (w >> (i + 1)) > 2 ? w >> (i + 1) : 2;
		bloomH[i] = (h >> (i + 1)) > 2 ? h >> (i + 1) : 2;
		colorTarget (&fboBloom[i], &texBloom[i], GL_RGBA16F, bloomW[i],
				bloomH[i]);
	}
	for (i = 0; i < 3; ++i)
	{
		G.BindBuffer (GL_PIXEL_PACK_BUFFER, pbo[i]);
		G.BufferData (GL_PIXEL_PACK_BUFFER, (GLsizeiptr) w * h * 4, NULL,
				GL_STREAM_READ);
	}
	G.BindBuffer (GL_PIXEL_PACK_BUFFER, 0);
	pboFilled = 0;
	free (outPixels);
	outPixels = malloc ((size_t) w * h * 4);
	outW = w;
	outH = h;
}

static void
upload (GPUModel *g, const L3D_Model *m)
{
	int i, j;
	if (g->ready || !m)
		return;
	for (i = 0; i < m->num_parts; ++i)
	{
		const L3D_Part *p = &m->parts[i];
		GPUPart *q = &g->part[i];
		G.GenVertexArrays (1, &q->vao);
		G.BindVertexArray (q->vao);
		G.GenBuffers (1, &q->vbo);
		G.BindBuffer (GL_ARRAY_BUFFER, q->vbo);
		G.BufferData (GL_ARRAY_BUFFER, sizeof (L3D_Vertex) * p->num_verts,
				p->verts, GL_STATIC_DRAW);
		G.GenBuffers (1, &q->ibo);
		G.BindBuffer (GL_ELEMENT_ARRAY_BUFFER, q->ibo);
		G.BufferData (GL_ELEMENT_ARRAY_BUFFER,
				sizeof (unsigned) * p->num_indices, p->indices,
				GL_STATIC_DRAW);
		for (j = 0; j < 4; ++j)
			G.EnableVertexAttribArray (j);
		G.VertexAttribPointer (0, 3, GL_FLOAT, GL_FALSE,
				sizeof (L3D_Vertex), (const void *) 0);
		G.VertexAttribPointer (1, 3, GL_FLOAT, GL_FALSE,
				sizeof (L3D_Vertex), (const void *) 12);
		G.VertexAttribPointer (2, 4, GL_UNSIGNED_BYTE, GL_TRUE,
				sizeof (L3D_Vertex), (const void *) 24);
		G.VertexAttribPointer (3, 4, GL_UNSIGNED_BYTE, GL_TRUE,
				sizeof (L3D_Vertex), (const void *) 28);
		q->count = p->num_indices;
	}
	g->ready = 1;
}

/* ------------------------------- The planet ----------------------------- */

static struct
{
	float sun[3], sunCol[3], sunPower;
	float zenith[3], horizon[3], amb[3];
	float air, fog;
	float sea;
	float heat, cracks, frost, clouds, cloudAlt;
	float mapMax;
	float seed;
} env;

static float srgb (float c) { return powf (c, 2.2f); }

/* Work out what the place looks like from what the game knows about it */
static void
setupEnvironment (void)
{
	const L3D_Planet *p = &planet;
	size_t n = (size_t) p->width * p->height, i;
	double s[3] = {0, 0, 0};
	float avg[3], l, az, el, k, tint[3], cold, hot, d;
	int j;

	for (i = 0; i < n; i += 7)
		for (j = 0; j < 3; ++j)
			s[j] += p->rgba[i * 4 + j];
	for (j = 0; j < 3; ++j)
		avg[j] = srgb ((float) (s[j] / (n / 7) / 255.0));
	l = fmaxf (avg[0], fmaxf (avg[1], fmaxf (avg[2], 0.02f)));

	env.seed = (float) (p->seed % 997);
	az = (p->seed >> 3) % 628 / 100.0f;
	el = 0.38f + ((p->seed >> 11) % 100) / 100.0f * 0.42f;
	env.sun[0] = cosf (el) * sinf (az);
	env.sun[1] = sinf (el);
	env.sun[2] = cosf (el) * cosf (az);

	d = clampf (p->atmosphere, 0, 5);
	env.air = d < 0.02f ? 0 : clampf (0.35f + 0.65f * d, 0, 1.6f);
	cold = smooth (-10, -110, p->temperature);
	hot = smooth (60, 330, p->temperature);

	/* thin air scatters blue, thick air takes on the colour of the dust */
	k = clampf (0.35f + 0.22f * d + 0.3f * hot, 0, 0.9f);
	tint[0] = mixf (0.16f + 0.45f * hot, avg[0] / l, k);
	tint[1] = mixf (0.38f - 0.06f * hot, avg[1] / l, k);
	tint[2] = mixf (1.0f - 0.72f * hot, avg[2] / l, k);
	for (j = 0; j < 3; ++j)
	{
		float sc = p->sun_color[j];
		float air1 = clampf (env.air, 0, 1);
		env.sunCol[j] = mixf (1, sc, 0.65f);
		env.zenith[j] = tint[j] * tint[j] * (0.10f + 0.36f * (1 - exp (-d * 1.6f)))
				* mixf (1, sc, 0.4f) * air1;
		env.horizon[j] = mixf (tint[j], 0.8f, 0.30f) * 0.62f
				* mixf (1, sc, 0.5f) * air1;
		env.amb[j] = 0.040f + env.zenith[j] * 0.55f + env.horizon[j] * 0.34f;
	}
	env.sunPower = 3.0f - 0.9f * clampf (d * 0.4f, 0, 1);
	env.fog = d < 0.02f ? 0 : 0.0013f + 0.0021f * powf (d, 0.8f)
			+ 0.0005f * p->weather;

	env.heat = smooth (180, 420, p->temperature);
	env.cracks = clampf (0.12f + 0.7f * smooth (25, 200, p->temperature)
			+ 0.07f * p->tectonics, 0, 1);
	env.frost = cold * (0.35f + 0.5f * clampf (d, 0, 1));
	env.clouds = d < 0.15f ? 0 : clampf (0.12f + 0.11f * p->weather
			+ 0.07f * d, 0, 0.95f);
	env.cloudAlt = 130;
}

static int
isBlue (const unsigned char *c)
{
	return c[2] > 40 && c[2] > c[0] * 1.25f && c[2] > c[1] * 0.95f;
}

/* how much of the map is painted as sea? */
static float
wetShare (void)
{
	size_t n = (size_t) planet.width * planet.height, i, k = 0;
	for (i = 0; i < n; ++i)
		k += isBlue (planet.rgba + i * 4);
	return k * 20 < n ? 0.35f : clampf ((float) k / n, 0.15f, 0.72f);
}

/* The detail added to the terrain moves the shoreline about, so make a copy
 * of the colour map where dry land colours extend under the sea. */
static unsigned char *
splitShore (const float *elev, float amp)
{
	int w = planet.width, h = planet.height, x, y, lv, i;
	int lw[10], lh[10];
	float *l[10];
	unsigned char *out;

	if (planet.liquid != L3D_LIQ_WATER)
		return NULL;
	lw[0] = w;
	lh[0] = h;
	for (lv = 0; lv < 10; ++lv)
	{
		if (lv)
		{
			lw[lv] = (lw[lv - 1] + 1) / 2;
			lh[lv] = (lh[lv - 1] + 1) / 2;
		}
		l[lv] = calloc ((size_t) lw[lv] * lh[lv] * 4, sizeof (float));
	}
	for (i = 0; i < w * h; ++i)
	{
		const unsigned char *c = planet.rgba + i * 4;
		if (isBlue (c) || elev[i] * amp < env.sea - 1)
			continue;
		l[0][i * 4] = c[0];
		l[0][i * 4 + 1] = c[1];
		l[0][i * 4 + 2] = c[2];
		l[0][i * 4 + 3] = 1;
	}
	for (lv = 1; lv < 10; ++lv)
		for (y = 0; y < lh[lv - 1]; ++y)
			for (x = 0; x < lw[lv - 1]; ++x)
				for (i = 0; i < 4; ++i)
					l[lv][((y / 2) * lw[lv] + x / 2) * 4 + i]
							+= l[lv - 1][(y * lw[lv - 1] + x) * 4 + i];
	out = malloc ((size_t) w * h * 4);
	for (y = 0; y < h; ++y)
		for (x = 0; x < w; ++x)
		{
			float c[3] = {110, 110, 110};
			unsigned char *o = out + ((size_t) y * w + x) * 4;
			/* coarse to fine, taking whatever is known at each level */
			for (lv = 9; lv >= 0; --lv)
			{
				float sc = 1.0f / (1 << lv), q[4] = {0, 0, 0, 0}, a;
				float fx = (x + 0.5f) * sc - 0.5f, fy = (y + 0.5f) * sc - 0.5f;
				int ix = (int) floorf (fx), iy = (int) floorf (fy), k;
				fx -= ix;
				fy -= iy;
				for (k = 0; k < 4; ++k)
				{
					int px = ix + (k & 1), py = iy + (k >> 1);
					float wt = (k & 1 ? fx : 1 - fx) * (k >> 1 ? fy : 1 - fy);
					const float *t;
					px = px < 0 ? 0 : px >= lw[lv] ? lw[lv] - 1 : px;
					py = py < 0 ? 0 : py >= lh[lv] ? lh[lv] - 1 : py;
					t = l[lv] + (py * lw[lv] + px) * 4;
					for (i = 0; i < 4; ++i)
						q[i] += t[i] * wt;
				}
				if (q[3] <= 0.001f)
					continue;
				a = q[3] > 1 ? 1 : q[3];
				for (i = 0; i < 3; ++i)
					c[i] += (q[i] / q[3] - c[i]) * a;
			}
			for (i = 0; i < 3; ++i)
				o[i] = (unsigned char) c[i];
			o[3] = 255;
		}
	for (lv = 0; lv < 10; ++lv)
		free (l[lv]);
	return out;
}

static void
bakePlanet (void)
{
	const L3D_Planet *p = &planet;
	int w = p->width, h = p->height, x, y, i, pass;
	size_t n = (size_t) w * h;
	float *a = malloc (n * sizeof (float)), *b = malloc (n * sizeof (float));
	unsigned hist[256];
	float lo, hi, amp, ker[13], ks = 0;
	size_t acc;
	const int R = 6;
	unsigned char *land;

	memset (hist, 0, sizeof (hist));
	for (i = 0; i < (int) n; ++i)
	{
		a[i] = p->elevation[i];
		++hist[p->elevation[i] + 128];
	}
	for (acc = 0, i = 0; i < 255 && acc < n / 50; ++i)
		acc += hist[i];
	lo = i - 129.0f;
	for (acc = 0, i = 255; i > 0 && acc < n / 50; --i)
		acc += hist[i];
	hi = i - 127.0f;
	if (hi - lo < 4)
		hi = lo + 4;

	/* the original map is made of blocky faults: soften them */
	for (i = -R; i <= R; ++i)
		ks += ker[i + R] = expf (-i * i / (2 * 3.2f * 3.2f));
	for (i = 0; i <= 2 * R; ++i)
		ker[i] /= ks;
	for (pass = 0; pass < 2; ++pass)
	{
		for (y = 0; y < h; ++y)
			for (x = 0; x < w; ++x)
			{
				float s = 0;
				for (i = -R; i <= R; ++i)
				{
					int q = x + i;
					q = q < 0 ? q + w : q >= w ? q - w : q;
					s += a[y * w + q] * ker[i + R];
				}
				b[y * w + x] = s;
			}
		for (y = 0; y < h; ++y)
			for (x = 0; x < w; ++x)
			{
				float s = 0;
				for (i = -R; i <= R; ++i)
				{
					int q = y + i;
					q = q < 0 ? 0 : q >= h ? h - 1 : q;
					s += b[q * w + x] * ker[i + R];
				}
				a[y * w + x] = pass ? clampf ((s - lo) / (hi - lo), -0.15f,
						1.2f) : s;
			}
	}

	amp = 24 + 2.4f * p->tectonics;
	env.sea = -1000;
	if (p->liquid != L3D_LIQ_NONE)
	{	/* fill the lowest part of the map */
		float want = p->liquid == L3D_LIQ_WATER ? wetShare () : 0.27f;
		memset (hist, 0, sizeof (hist));
		for (i = 0; i < (int) n; ++i)
			++hist[(int) clampf ((a[i] + 0.2f) / 1.5f * 255, 0, 255)];
		for (acc = 0, i = 0; i < 255 && acc < n * want; ++i)
			acc += hist[i];
		env.sea = ((i / 255.0f) * 1.5f - 0.2f) * amp;
	}

	land = splitShore (a, amp);
	G.PixelStorei (GL_UNPACK_ALIGNMENT, 1);
	if (texElev)
		G.DeleteTextures (1, &texElev);
	texElev = makeTex (GL_R32F, w, h, GL_RED, GL_FLOAT, a, GL_NEAREST,
			GL_NEAREST, GL_REPEAT, GL_CLAMP_TO_EDGE);
	if (texColor)
		G.DeleteTextures (1, &texColor);
	texColor = makeTex (GL_SRGB8_ALPHA8, w, h, GL_RGBA, GL_UNSIGNED_BYTE,
			p->rgba, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_REPEAT,
			GL_MIRRORED_REPEAT);
	mipsAndAniso (texColor);
	if (texLand)
		G.DeleteTextures (1, &texLand);
	texLand = makeTex (GL_SRGB8_ALPHA8, w, h, GL_RGBA, GL_UNSIGNED_BYTE,
			land ? land : p->rgba, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR,
			GL_REPEAT, GL_MIRRORED_REPEAT);
	mipsAndAniso (texLand);
	free (land);
	free (a);
	free (b);

	if (hmW != w * HSCALE || hmH != h * HSCALE)
	{
		hmW = w * HSCALE;
		hmH = h * HSCALE;
		free (heights);
		heights = malloc (sizeof (float) * hmW * hmH);
		if (texHeight)
		{
			G.DeleteTextures (1, &texHeight);
			G.DeleteTextures (1, &texNormal);
		}
		texHeight = makeTex (GL_R32F, hmW, hmH, GL_RED, GL_FLOAT, NULL,
				GL_NEAREST, GL_NEAREST, GL_REPEAT, GL_CLAMP_TO_EDGE);
		texNormal = makeTex (GL_RGBA16F, hmW, hmH, GL_RGBA, GL_FLOAT, NULL,
				GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_REPEAT,
				GL_MIRRORED_REPEAT);
	}

	G.Disable (GL_BLEND);
	G.Disable (GL_DEPTH_TEST);
	G.Viewport (0, 0, hmW, hmH);
	G.BindFramebuffer (GL_FRAMEBUFFER, fboBake);
	G.FramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			GL_TEXTURE_2D, texHeight, 0);
	G.UseProgram (prHeight);
	bindTex (5, texElev);
	G.Uniform1f (G.GetUniformLocation (prHeight, "uSeed"), env.seed);
	G.Uniform2f (G.GetUniformLocation (prHeight, "uSize"), (float) w,
			(float) h);
	G.Uniform4f (G.GetUniformLocation (prHeight, "uShape"), amp,
			7 + p->tectonics, 3.2f, p->cratered ? 1.0f : 0.0f);
	fullscreen ();
	G.PixelStorei (GL_PACK_ALIGNMENT, 1);
	G.ReadPixels (0, 0, hmW, hmH, GL_RED, GL_FLOAT, heights);

	G.FramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			GL_TEXTURE_2D, texNormal, 0);
	G.UseProgram (prNormal);
	bindTex (4, texHeight);
	G.Uniform2f (G.GetUniformLocation (prNormal, "uSize"), (float) w,
			(float) h);
	fullscreen ();
	mipsAndAniso (texNormal);
}

/* height of whatever you would stand on */
static float
groundAt (float mx, float my)
{
	float fx = mx * HSCALE - 0.5f, fy = my * HSCALE - 0.5f, h, d, wall;
	int x, y, x1, y1;

	d = my < 0 ? -my : my > planet.height ? my - planet.height : 0;
	wall = smooth (0, 70, d) * 46;
	if (fy < 0)
		fy = -fy;
	if (fy > hmH - 1)
		fy = 2 * (hmH - 1) - fy;
	fy = clampf (fy, 0, hmH - 1.001f);
	fx = fmodf (fx, (float) hmW);
	if (fx < 0)
		fx += hmW;
	x = (int) fx % hmW;
	y = (int) fy;
	fx -= floorf (fx);
	fy -= y;
	x1 = (x + 1) % hmW;
	y1 = y + 1 < hmH ? y + 1 : y;
	h = mixf (mixf (heights[y * hmW + x], heights[y * hmW + x1], fx),
			mixf (heights[y1 * hmW + x], heights[y1 * hmW + x1], fx), fy);
	h += wall;
	return h < env.sea ? env.sea : h;
}

/* ------------------------------- Particles ------------------------------ */

typedef struct { float pos[4], col[4], uv[4]; } PartVert;
#define MAX_PART_VERTS (6 * 5000)
static PartVert *pv;
static int npv;

/* camera basis in flat space, for billboards */
static float camRight[3], camUp[3], camPos[3];

static void
quad (float p[4][3], const float col[4], float shape, float seed)
{
	static const int ix[6] = {0, 1, 2, 0, 2, 3};
	static const float uv[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
	int i;
	if (npv + 6 > MAX_PART_VERTS)
		return;
	for (i = 0; i < 6; ++i)
	{
		PartVert *v = &pv[npv++];
		memcpy (v->pos, p[ix[i]], 12);
		v->pos[3] = 1;
		memcpy (v->col, col, 16);
		v->uv[0] = uv[ix[i]][0]; v->uv[1] = uv[ix[i]][1];
		v->uv[2] = shape; v->uv[3] = seed;
	}
}

/* alpha 0: purely additive */
static void
sprite (float x, float y, float z, float size, float r, float g, float b,
		float a, int shape, float seed)
{
	float p[4][3], col[4];
	int i, j;
	static const float s[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
	float c[3];
	c[0] = x; c[1] = y; c[2] = z;
	for (i = 0; i < 4; ++i)
		for (j = 0; j < 3; ++j)
			p[i][j] = c[j] + (camRight[j] * s[i][0] + camUp[j] * s[i][1])
					* size;
	col[0] = r; col[1] = g; col[2] = b; col[3] = a;
	quad (p, col, (float) shape, seed);
}

static void
beam (const float a[3], const float b[3], float width, float r, float g,
		float bl)
{
	float d[3], v[3], n[3], p[4][3], col[4], l;
	int j;
	for (j = 0; j < 3; ++j)
	{
		d[j] = b[j] - a[j];
		v[j] = (a[j] + b[j]) * 0.5f - camPos[j];
	}
	n[0] = d[1] * v[2] - d[2] * v[1];
	n[1] = d[2] * v[0] - d[0] * v[2];
	n[2] = d[0] * v[1] - d[1] * v[0];
	l = sqrtf (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
	if (l < 1e-6f)
		return;
	for (j = 0; j < 3; ++j)
	{
		n[j] *= width / l;
		p[0][j] = a[j] - n[j];
		p[1][j] = a[j] + n[j];
		p[2][j] = b[j] + n[j];
		p[3][j] = b[j] - n[j];
	}
	col[0] = r; col[1] = g; col[2] = bl; col[3] = 0;
	quad (p, col, 2, 0);
}

/* long-lived particles, in surface coordinates */
typedef struct
{
	float x, y, z, vx, vy, vz;
	float size, grow, life, max, r, g, b, a, drag, grav, seed;
	int shape;
} Puff;
#define MAX_PUFFS 900
static Puff puffs[MAX_PUFFS];
static int nextPuff;

static float
frnd (void)
{
	static unsigned s = 12345;
	s = s * 1664525u + 1013904223u;
	return ((s >> 8) & 0xffff) / 65536.0f;
}
static float srnd (void) { return frnd () * 2 - 1; }

static Puff *
puff (float x, float y, float z, float life, float size, int shape)
{
	Puff *p = &puffs[nextPuff++ % MAX_PUFFS];
	memset (p, 0, sizeof (*p));
	p->x = x; p->y = y; p->z = z;
	p->life = p->max = life;
	p->size = size;
	p->shape = shape;
	p->seed = frnd ();
	return p;
}

/* ---------------------------------- HUD --------------------------------- */

typedef struct { float pos[2], uv[4], col[4]; } HudVert;
#define MAX_HUD_VERTS 60000
static HudVert *hv;
static int nhv;
static float hudPx;     /* size of a pixel in HUD units */

typedef struct { float r, g, b, a; } Col;
static Col col4 (float r, float g, float b, float a)
{
	Col c = {r, g, b, a};
	return c;
}

static void
hudQuad4 (const float p[4][2], const float uv[4][2], float mode, float prm,
		Col c)
{
	static const int ix[6] = {0, 1, 2, 0, 2, 3};
	int i;
	if (nhv + 6 > MAX_HUD_VERTS)
		return;
	for (i = 0; i < 6; ++i)
	{
		HudVert *v = &hv[nhv++];
		v->pos[0] = p[ix[i]][0]; v->pos[1] = p[ix[i]][1];
		v->uv[0] = uv[ix[i]][0]; v->uv[1] = uv[ix[i]][1];
		v->uv[2] = mode; v->uv[3] = prm;
		v->col[0] = c.r; v->col[1] = c.g; v->col[2] = c.b; v->col[3] = c.a;
	}
}
static void
hudShape (float cx, float cy, float rx, float ry, float mode, float prm, Col c)
{
	float p[4][2] = {{cx - rx, cy - ry}, {cx + rx, cy - ry},
			{cx + rx, cy + ry}, {cx - rx, cy + ry}};
	static const float uv[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
	hudQuad4 (p, uv, mode, prm, c);
}
static void hudRect (float x0, float y0, float x1, float y1, Col c)
{
	hudShape ((x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2, 0,
			0, c);
}
static void
hudLine (float x0, float y0, float x1, float y1, float w, Col c)
{
	float dx = x1 - x0, dy = y1 - y0, l = sqrtf (dx * dx + dy * dy);
	float nx, ny, p[4][2];
	static const float uv[4][2] = {{-1, 0}, {1, 0}, {1, 1}, {-1, 1}};
	w = fmaxf (w, hudPx * 1.1f);
	if (l < 1e-6f)
		return;
	dx /= l; dy /= l;
	nx = -dy * w; ny = dx * w;
	x0 -= dx * w * 0.5f; y0 -= dy * w * 0.5f;
	x1 += dx * w * 0.5f; y1 += dy * w * 0.5f;
	p[0][0] = x0 - nx; p[0][1] = y0 - ny;
	p[1][0] = x0 + nx; p[1][1] = y0 + ny;
	p[2][0] = x1 + nx; p[2][1] = y1 + ny;
	p[3][0] = x1 - nx; p[3][1] = y1 - ny;
	hudQuad4 (p, uv, 1, 0, c);
}

/* Strokes on a 4x6 grid, y down; digits in pairs, comma lifts the pen */
static const char *
glyph (int ch)
{
	switch (ch)
	{
	case 'A': return "0602204246,0444";
	case 'B': return "06003041423303,3344453606";
	case 'C': return "4130100105163645";
	case 'D': return "06002042442606";
	case 'E': return "40000646,0333";
	case 'F': return "400006,0333";
	case 'G': return "41301001051636454323";
	case 'H': return "0006,4046,0343";
	case 'I': return "1030,2026,1636";
	case 'J': return "4045361605";
	case 'K': return "0006,400346";
	case 'L': return "000646";
	case 'M': return "0600234046";
	case 'N': return "06004640";
	case 'O': return "103041453616050110";
	case 'P': return "06003041423303";
	case 'Q': return "103041453616050110,2446";
	case 'R': return "06003041423303,2346";
	case 'S': return "41301001021333444536" "1605";
	case 'T': return "0040,2026";
	case 'U': return "000516364540";
	case 'V': return "002640";
	case 'W': return "0016233640";
	case 'X': return "0046,4006";
	case 'Y': return "002340,2326";
	case 'Z': return "00400646";
	case '0': return "103041453616050110,3115";
	case '1': return "112026,1636";
	case '2': return "01103041420646";
	case '3': return "01103041423313,334445361605";
	case '4': return "36300444";
	case '5': return "400002324345361605";
	case '6': return "30100105163645443303";
	case '7': return "004016";
	case '8': return "103041423313020110,1304051636454433";
	case '9': return "4233130201103041453616";
	case '.': return "2526";
	case ',': return "2516";
	case '-': return "1333";
	case '+': return "2125,0343";
	case ':': return "2122,2425";
	case '/': return "0640";
	case '\'': return "2021";
	case '%': return "0640,0001,4546";
	case '(': return "30111536";
	case ')': return "10313516";
	case '!': return "2024,2526";
	case '^': return "1030321210"; /* degrees */
	case '>': return "103316";
	case '<': return "301336";
	}
	return "";
}

static float textWidth (const char *s, float h)
{
	return ((float) strlen (s) * 6 - 2) * h / 6;
}

/* h: cap height; align 0 left, 1 centre, 2 right */
static void
hudText (float x, float y, float h, const char *s, int align, Col c)
{
	float u = h / 6, w = fmaxf (h * 0.10f, hudPx * 1.0f);
	if (align)
		x -= textWidth (s, h) * align * 0.5f;
	for (; *s; ++s, x += 6 * u)
	{
		const char *g = glyph (toupper ((unsigned char) *s));
		int have = 0;
		float px = 0, py = 0;
		while (*g)
		{
			float nx, ny;
			if (*g == ',')
			{
				have = 0;
				++g;
				continue;
			}
			nx = x + (g[0] - '0') * u;
			ny = y + h - (g[1] - '0') * u;
			if (have)
				hudLine (px, py, nx, ny, w, c);
			px = nx; py = ny;
			have = 1;
			g += 2;
		}
	}
}
static void
hudPrintf (float x, float y, float h, int align, Col c, const char *fmt, ...)
{
	char buf[128];
	va_list ap;
	va_start (ap, fmt);
	vsnprintf (buf, sizeof (buf), fmt, ap);
	va_end (ap);
	hudText (x, y, h, buf, align, c);
}

static const float elemCol[8][3] = {
	{0.25f, 0.85f, 0.95f}, {1.0f, 0.25f, 0.25f}, {0.75f, 0.78f, 0.82f},
	{0.35f, 0.5f, 1.0f}, {0.3f, 0.95f, 0.4f}, {1.0f, 0.85f, 0.2f},
	{1.0f, 0.55f, 0.15f}, {0.85f, 0.35f, 1.0f}};

/* ------------------------------ Frame state ----------------------------- */

static struct
{
	int serial;
	float x, y;               /* interpolated surface position */
	float heading, speed;
	float camY, pitch, roll;  /* smoothed */
	float vy;
	float bank, thrust;
	float shake;
	float alt;
	float damage, shield, dead, flash;
	float textAge;
	int textId;
	char text[64];
	int lastDamage;
	float fade;
	float kick;               /* weapon recoil */
	int lastBolts;
	float touchdown;
	int prevPhase;
	float lookYaw;
	float cockX, cockY;
	float gone;               /* time since death */
} v;

static L3D_State st;          /* interpolated copy */

static void
interpolate (double now)
{
	double span;
	float t, dx;
	int i, j;
	const L3D_State *a = &snap[0], *b = &snap[1];

	st = *b;
	span = snapTime[1] - snapTime[0];
	if (span < 0.005)
		span = 0.005;
	t = clampf ((float) ((now - snapTime[1]) / span), 0, 1);

	dx = b->x - a->x;
	if (dx > planet.width / 2)
		dx -= planet.width;
	else if (dx < -planet.width / 2)
		dx += planet.width;
	st.x = a->x + dx * t;
	st.y = mixf (a->y, b->y, t);
	st.heading = a->heading + wrapAngle (b->heading - a->heading) * t;
	st.speed = mixf (a->speed, b->speed, t);
	if (a->phase == b->phase)
		st.phase_t = mixf (a->phase_t, b->phase_t, t);

	for (i = 0; i < st.num_objects; ++i)
	{
		L3D_Object *o = &st.objects[i];
		for (j = 0; j < a->num_objects; ++j)
			if (a->objects[j].id == o->id && a->objects[j].kind == o->kind)
			{
				const L3D_Object *q = &a->objects[j];
				float ox = o->x - q->x;
				if (ox > planet.width / 2)
					ox -= planet.width;
				else if (ox < -planet.width / 2)
					ox += planet.width;
				if (fabsf (ox) > 40 || fabsf (o->y - q->y) > 40)
					break;
				if (o->kind != L3D_OBJ_LIGHTNING)
				{
					o->x = q->x + ox * t;
					o->y = mixf (q->y, o->y, t);
				}
				if (o->t > q->t)
					o->t = mixf (q->t, o->t, t);
				break;
			}
	}
}

/* offset on the map from the camera, the short way around */
static float
relX (float x)
{
	float d = fmodf (x - v.x, (float) planet.width);
	if (d > planet.width / 2)
		d -= planet.width;
	else if (d < -planet.width / 2)
		d += planet.width;
	return d;
}

/* creatures turn smoothly, whatever the simulation says */
#define TURN_SLOTS 256
static struct { unsigned id; float h; } turnSlot[TURN_SLOTS];

static float
smoothHeading (const L3D_Object *o, float dt)
{
	unsigned k = (o->id * 2654435761u) >> 24;
	if (turnSlot[k].id != o->id)
	{
		turnSlot[k].id = o->id;
		turnSlot[k].h = o->heading;
	}
	turnSlot[k].h += wrapAngle (o->heading - turnSlot[k].h)
			* (1 - expf (-7 * dt));
	turnSlot[k].h = wrapAngle (turnSlot[k].h);
	return turnSlot[k].h;
}

/* -------------------------------- Drawing ------------------------------- */

static FrameU U;
static GLuint curProg;
static GLint locPart, locObj, locObj2, locFlash;

static void
useObjectProgram (GLuint p)
{
	curProg = p;
	G.UseProgram (p);
	locPart = G.GetUniformLocation (p, "uPart");
	locObj = G.GetUniformLocation (p, "uObj");
	locObj2 = G.GetUniformLocation (p, "uObj2");
	locFlash = G.GetUniformLocation (p, "uFlash");
}

static M4
animMatrix (const L3D_Anim *a, float t, float moving)
{
	float w = t * a->freq + a->phase, s;
	M4 T, I;

	switch (a->mode)
	{
	case L3D_ANIM_SWING:
	case L3D_ANIM_WALK:
	case L3D_ANIM_SPIN:
		s = a->mode == L3D_ANIM_SPIN ? w * a->amp
				: a->amp * sinf (w)
				* (a->mode == L3D_ANIM_WALK ? 0.12f + 0.88f * moving : 1);
		T = m4Translate (a->pivot[0], a->pivot[1], a->pivot[2]);
		I = m4Translate (-a->pivot[0], -a->pivot[1], -a->pivot[2]);
		return m4Mul (T, m4Mul (m4Rotate (s, a->axis[0], a->axis[1],
				a->axis[2]), I));
	case L3D_ANIM_BOB:
		s = a->amp * sinf (w);
		return m4Translate (a->axis[0] * s, a->axis[1] * s, a->axis[2] * s);
	case L3D_ANIM_HOP:
		s = a->amp * fabsf (sinf (w)) * (0.2f + 0.8f * moving);
		return m4Translate (a->axis[0] * s, a->axis[1] * s, a->axis[2] * s);
	case L3D_ANIM_PULSE:
		s = 1 + a->amp * sinf (w);
		T = m4Translate (a->pivot[0], a->pivot[1], a->pivot[2]);
		I = m4Translate (-a->pivot[0], -a->pivot[1], -a->pivot[2]);
		return m4Mul (T, m4Mul (m4Scale (s, 1 / (s * s) * 0.5f + s * 0.5f, s),
				I));
	case L3D_ANIM_ORBIT:
	{
		/* any two directions across the axis */
		float x = a->axis[0], y = a->axis[1], z = a->axis[2];
		float ux = y, uy = -x, uz = 0, l = sqrtf (ux * ux + uy * uy);
		float vx, vy, vz, c = cosf (w) * a->amp;
		if (l < 0.1f)
			ux = 1, uy = 0, l = 1;
		ux /= l; uy /= l;
		vx = y * uz - z * uy; vy = z * ux - x * uz; vz = x * uy - y * ux;
		s = sinf (w) * a->amp;
		T = m4Translate (ux * c + vx * s, uy * c + vy * s, uz * c + vz * s);
		return m4Mul (T, m4Rotate (-w, 0, y < 0 ? -1.0f : 1.0f, 0));
	}
	}
	return m4Ident ();
}

typedef struct
{
	const L3D_Model *m;
	GPUModel *g;
	float x, y, z, heading;
	float time, moving, scale, scaleY;
	float flash[4];
} DrawItem;
static DrawItem items[L3D_MAX_OBJECTS];
static int numItems;

static void
drawItems (int shadow)
{
	int i, j;
	for (i = 0; i < numItems; ++i)
	{
		const DrawItem *d = &items[i];
		M4 r = animMatrix (&d->m->root, d->time, d->moving);
		if (shadow && d->x * d->x + d->z * d->z > 130 * 130)
			continue;
		G.Uniform4f (locObj, d->x, d->y, d->z, d->heading);
		G.Uniform4f (locObj2, d->scale, d->scaleY, 0, shadow ? 1.0f : 0.0f);
		if (locFlash >= 0)
			G.Uniform4f (locFlash, d->flash[0], d->flash[1], d->flash[2],
					d->flash[3]);
		for (j = 0; j < d->m->num_parts; ++j)
		{
			M4 m = m4Mul (r, animMatrix (&d->m->parts[j].anim, d->time,
					d->moving));
			G.UniformMatrix4fv (locPart, 1, GL_FALSE, m.m);
			G.BindVertexArray (d->g->part[j].vao);
			G.DrawElements (GL_TRIANGLES, d->g->part[j].count,
					GL_UNSIGNED_INT, NULL);
		}
	}
}

#define MAX_ROCKS 3000
static float rocks[4][MAX_ROCKS][8];
static int numRocks[4];

static unsigned
hash2i (int x, int y, unsigned s)
{
	unsigned h = (unsigned) x * 374761393u + (unsigned) y * 668265263u
			+ s * 2246822519u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

static void
scatterRocks (void)
{
	static const struct { float cell; int span; float lo, hi, prob; } tier[2]
			= {{5.5f, 17, 0.15f, 0.75f, 0.42f}, {22, 11, 0.8f, 2.6f, 0.30f}};
	int t, x, y;

	memset (numRocks, 0, sizeof (numRocks));
	if (v.alt > 170)
		return;
	for (t = 0; t < 2; ++t)
	{
		/* a whole number of cells around the planet */
		int around = (int) (planet.width / tier[t].cell + 0.5f);
		float cell = (float) planet.width / around;
		int cx = (int) floorf (v.x / cell), cy = (int) floorf (v.y / cell);
		for (y = cy - tier[t].span; y <= cy + tier[t].span; ++y)
			for (x = cx - tier[t].span; x <= cx + tier[t].span; ++x)
			{
				int wx = ((x % around) + around) % around, k;
				unsigned h = hash2i (wx, y, planet.seed + t * 77);
				float r1 = (h & 1023) / 1023.0f;
				float r2 = ((h >> 10) & 1023) / 1023.0f;
				float r3 = ((h >> 20) & 1023) / 1023.0f;
				float rx, rz, mx, my, d, s, hy, *o;
				if (r1 > tier[t].prob)
					continue;
				mx = (x + 0.1f + 0.8f * r2) * cell;
				my = (y + 0.1f + 0.8f * r3) * cell;
				if (my < 0 || my > planet.height)
					continue;
				rx = mx - v.x;
				rz = my - v.y;
				d = sqrtf (rx * rx + rz * rz) / (tier[t].span * cell);
				if (d > 1)
					continue;
				hy = groundAt (mx, my);
				if (hy <= env.sea + 0.2f)
					continue;
				r1 /= tier[t].prob;
				s = mixf (tier[t].lo, tier[t].hi, r1 * r1 * r1)
						* smooth (1, 0.75f, d);
				k = h % 4;
				if (numRocks[k] >= MAX_ROCKS)
					continue;
				o = rocks[k][numRocks[k]++];
				o[0] = rx; o[1] = hy - s * 0.12f; o[2] = rz; o[3] = s;
				o[4] = r2 * 40; o[5] = 0.7f + 0.6f * r3;
				o[6] = (r3 - 0.5f) * 0.7f; o[7] = 0;
			}
	}
}

static void
drawRocks (int shadow)
{
	int k;
	size_t off = 0;
	G.BindBuffer (GL_ARRAY_BUFFER, vboRocks);
	if (shadow || !off)
	{
		G.BufferData (GL_ARRAY_BUFFER, sizeof (rocks), NULL, GL_STREAM_DRAW);
		for (k = 0; k < 4; ++k)
			G.BufferSubData (GL_ARRAY_BUFFER, k * sizeof (rocks[0]),
					numRocks[k] * 32, rocks[k]);
	}
	G.Uniform4f (locObj2, 1, 1, 1, shadow ? 1.0f : 0.0f);
	if (locFlash >= 0)
		G.Uniform4f (locFlash, 0, 0, 0, 0);
	for (k = 0; k < 4; ++k)
	{
		if (!numRocks[k])
			continue;
		G.BindVertexArray (gRock[k].part[0].vao);
		G.BindBuffer (GL_ARRAY_BUFFER, vboRocks);
		off = k * sizeof (rocks[0]);
		G.EnableVertexAttribArray (4);
		G.EnableVertexAttribArray (5);
		G.VertexAttribPointer (4, 4, GL_FLOAT, GL_FALSE, 32,
				(const void *) off);
		G.VertexAttribPointer (5, 4, GL_FLOAT, GL_FALSE, 32,
				(const void *) (off + 16));
		G.VertexAttribDivisor (4, 1);
		G.VertexAttribDivisor (5, 1);
		G.DrawElementsInstanced (GL_TRIANGLES, gRock[k].part[0].count,
				GL_UNSIGNED_INT, NULL, numRocks[k]);
	}
}

/* ------------------------------ Scene set-up ---------------------------- */

static int numLights;
static int numQuakes;

static void
light (float x, float y, float z, float range, float r, float g, float b)
{
	int i = numLights, k;
	float d = x * x + z * z;
	if (i == 8)
	{	/* replace the farthest one */
		float best = d;
		i = -1;
		for (k = 0; k < 8; ++k)
		{
			float e = U.lightPos[k][0] * U.lightPos[k][0]
					+ U.lightPos[k][2] * U.lightPos[k][2];
			if (e > best)
				best = e, i = k;
		}
		if (i < 0)
			return;
	}
	else
		++numLights;
	U.lightPos[i][0] = x; U.lightPos[i][1] = y; U.lightPos[i][2] = z;
	U.lightPos[i][3] = range;
	U.lightCol[i][0] = r; U.lightCol[i][1] = g; U.lightCol[i][2] = b;
	U.lightCol[i][3] = 0;
}

static void
lightning (const L3D_Object *o, float rx, float rz, float gy, float t)
{
	unsigned tick = (unsigned) (t * 18);
	float a[3], b[3], top = env.cloudAlt * 0.9f + gy;
	unsigned h = hash2i ((int) o->id, (int) tick, 9);
	float sx = rx + ((h & 255) / 255.0f - 0.5f) * 70;
	float sz = rz + (((h >> 8) & 255) / 255.0f - 0.5f) * 70;
	int i, n = 22;
	float k = 2.2f + 2.0f * ((h >> 16) & 1);

	a[0] = sx; a[1] = top; a[2] = sz;
	for (i = 1; i <= n; ++i)
	{
		float u = (float) i / n, w = (1 - u) * 9 + 1.5f;
		unsigned q = hash2i ((int) h, i, 3);
		b[0] = mixf (sx, rx, u * u) + ((q & 255) / 255.0f - 0.5f) * w
				* (i < n);
		b[1] = mixf (top, gy, u);
		b[2] = mixf (sz, rz, u * u) + (((q >> 8) & 255) / 255.0f - 0.5f) * w
				* (i < n);
		beam (a, b, 1.1f, 2.2f * k, 2.6f * k, 4 * k);
		if (((q >> 16) & 7) == 0)
		{	/* fork */
			float c[3], e[3];
			int j;
			memcpy (c, b, 12);
			for (j = 0; j < 4; ++j)
			{
				unsigned z = hash2i ((int) q, j, 5);
				e[0] = c[0] + ((z & 255) / 255.0f - 0.5f) * 14;
				e[1] = c[1] - 4;
				e[2] = c[2] + (((z >> 8) & 255) / 255.0f - 0.5f) * 14;
				beam (c, e, 0.5f, k, 1.2f * k, 2 * k);
				memcpy (c, e, 12);
			}
		}
		memcpy (a, b, 12);
	}
	sprite (rx, gy + 1.5f, rz, 9, 3 * k, 3.5f * k, 6 * k, 0, 0, 0);
	light (rx, gy + 6, rz, 120, 14, 18, 30);
	v.flash = fmaxf (v.flash, 0.55f + 0.45f * ((h >> 20) & 1));
}

static void
buildScene (float dt, float time)
{
	int i, bolts = 0;

	numItems = numLights = numQuakes = 0;
	memset (U.lightPos, 0, sizeof (U.lightPos));
	memset (U.quake, 0, sizeof (U.quake));

	for (i = 0; i < st.num_objects; ++i)
	{
		const L3D_Object *o = &st.objects[i];
		float rx = relX (o->x), rz = o->y - v.y;
		float gy = groundAt (o->x, o->y);
		const L3D_Model *m = NULL;
		GPUModel *g = NULL;
		DrawItem *d;
		float ph = (o->id % 97) * 0.37f;

		if (v.alt > 420)
			continue;
		switch (o->kind)
		{
		case L3D_OBJ_MINERAL:
			m = mineralModel[o->sub & 7][o->size % 3];
			g = &gMineral[o->sub & 7][o->size % 3];
			gy -= 0.4f;
			break;
		case L3D_OBJ_CREATURE:
			if (o->sub >= 0 && o->sub < L3D_NUM_CREATURES)
			{
				m = creatureModel[o->sub];
				g = &gCreature[o->sub];
			}
			break;
		case L3D_OBJ_CANISTER:
			m = canisterModel;
			g = &gCanister;
			break;
		case L3D_OBJ_ENERGY:
			if (o->sub >= 0 && o->sub < L3D_NUM_ENERGY)
			{
				m = energyModel[o->sub];
				g = &gEnergy[o->sub];
			}
			gy -= 0.6f;
			break;
		case L3D_OBJ_BOLT:
		{
			float a[3], b[3], s = sinf (o->heading), c = -cosf (o->heading);
			float y = fmaxf (gy + 4.6f, mixf (v.camY - 1.2f, gy + 5,
					clampf (sqrtf (rx * rx + rz * rz) / 50, 0, 1)));
			++bolts;
			a[0] = rx - s * 4.5f; a[1] = y; a[2] = rz - c * 4.5f;
			b[0] = rx + s * 2.0f; b[1] = y; b[2] = rz + c * 2.0f;
			beam (a, b, 0.75f, 1.0f, 7.0f, 3.2f);
			sprite (b[0], y, b[2], 2.4f, 0.8f, 5, 2.2f, 0, 0, 0);
			light (rx, y, rz, 60, 0.9f, 6, 2.8f);
			continue;
		}
		case L3D_OBJ_LIGHTNING:
			lightning (o, rx, rz, gy, time);
			continue;
		case L3D_OBJ_QUAKE:
		{
			float r = 3 + o->t * 26, d2 = sqrtf (rx * rx + rz * rz);
			float amp = 1.9f * sinf (clampf (o->t, 0, 1) * PIf);
			if (numQuakes < 4 && o->t > 0.02f)
			{
				float *q = U.quake[numQuakes++];
				q[0] = rx; q[1] = rz; q[2] = r; q[3] = amp;
			}
			v.shake = fmaxf (v.shake, amp * 0.55f * smooth (90, 10, d2));
			if (frnd () < dt * 60)
			{
				float a = frnd () * 6.283f;
				Puff *p = puff (o->x + cosf (a) * r, gy + 0.5f,
						o->y + sinf (a) * r, 1.4f, 2.0f, 1);
				p->vy = 5 + 7 * frnd ();
				p->grow = 4; p->drag = 1.5f;
				p->r = env.amb[0] + 0.25f; p->g = env.amb[1] + 0.2f;
				p->b = env.amb[2] + 0.15f; p->a = 0.4f;
			}
			continue;
		}
		case L3D_OBJ_LAVA:
		{
			float s = sinf (clampf (o->t, 0, 1) * PIf);
			int k;
			for (k = 0; k < 9; ++k)
			{
				float u = fmodf (time * 1.6f + k * 0.111f + ph, 1.0f);
				float a = k * 2.4f + ph;
				float w = (1 - u) * 4.5f * s + 0.6f;
				sprite (rx + cosf (a) * w * 0.7f, gy + u * 13 * s + 1,
						rz + sinf (a) * w * 0.7f, w * 1.25f,
						(4.5f - 2.5f * u) * s, (1.6f - 1.35f * u) * s,
						(0.35f - 0.3f * u) * s, 0.25f * s * (1 - u), 1,
						fmodf (k * 0.37f + time * 0.4f, 7));
			}
			sprite (rx, gy + 1, rz, 9 * s, 3 * s, 0.8f * s, 0.1f * s, 0, 0, 0);
			light (rx, gy + 5, rz, 75, 9 * s, 2.8f * s, 0.5f * s);
			if (frnd () < dt * 25)
			{
				Puff *p = puff (o->x + srnd (), gy + 2, o->y + srnd (), 1.6f,
						0.35f, 0);
				p->vx = srnd () * 12; p->vz = srnd () * 12;
				p->vy = 14 + 16 * frnd ();
				p->grav = 26;
				p->r = 6; p->g = 2; p->b = 0.3f;
			}
			if (frnd () < dt * 6)
			{
				Puff *p = puff (o->x, gy + 9, o->y, 3, 2.5f, 1);
				p->vy = 7; p->grow = 3.5f; p->drag = 0.6f;
				p->r = p->g = p->b = 0.03f; p->a = 0.5f;
			}
			continue;
		}
		case L3D_OBJ_EXPLOSION:
			v.shake = fmaxf (v.shake, 2.5f * (1 - o->t));
			if (frnd () < dt * 90)
			{
				Puff *p = puff (o->x + srnd () * 3, v.camY + srnd () * 2,
						o->y + srnd () * 3, 0.9f, 1.4f, 1);
				float s = sinf (v.heading), c = -cosf (v.heading);
				p->x += s * 6; p->z += c * 6;
				p->vx = srnd () * 14; p->vz = srnd () * 14;
				p->vy = 6 + srnd () * 9;
				p->grow = 7; p->drag = 1;
				p->r = 6; p->g = 2.2f; p->b = 0.4f; p->a = 0.35f;
			}
			light (0, v.camY + 2, 0, 90, 20 * (1 - o->t), 8 * (1 - o->t), 2);
			continue;
		}

		if (!m || !g->ready || numItems >= L3D_MAX_OBJECTS)
			continue;
		if (rx * rx + rz * rz > 460 * 460)
			continue;
		if (o->kind != L3D_OBJ_ENERGY && v.alt < 60)
		{	/* When it is upon us it presses against the hull, preferably
			 * where it can be seen, instead of ending up around the camera */
			float r = sqrtf (rx * rx + rz * rz), min = m->radius + 3.5f;
			if (r < min)
			{
				float k = 0.7f * (1 - r / min), l;
				float ax = rx / min + sinf (v.heading) * k;
				float az = rz / min - cosf (v.heading) * k;
				l = sqrtf (ax * ax + az * az);
				if (l < 0.001f)
					ax = sinf (v.heading), az = -cosf (v.heading), l = 1;
				rx = ax / l * min;
				rz = az / l * min;
				gy = groundAt (v.x + rx, v.y + rz);
			}
		}
		d = &items[numItems++];
		memset (d, 0, sizeof (*d));
		d->m = m; d->g = g;
		d->x = rx; d->y = gy; d->z = rz;
		d->time = time + ph;
		d->moving = o->moving;
		d->scale = d->scaleY = 1;
		d->heading = o->kind == L3D_OBJ_CREATURE && o->moving
				? smoothHeading (o, dt) : o->kind == L3D_OBJ_CREATURE
				|| o->kind == L3D_OBJ_ENERGY ? atan2f (-rx, rz) : ph;
		if (o->kind == L3D_OBJ_CREATURE || o->kind == L3D_OBJ_ENERGY)
		{	/* stationary things face you as you arrive, then hold still */
			if (!o->moving)
			{
				unsigned k = (o->id * 2654435761u) >> 24;
				if (turnSlot[k].id != o->id || rx * rx + rz * rz > 150 * 150)
				{
					turnSlot[k].id = o->id;
					turnSlot[k].h = d->heading;
				}
				d->heading = turnSlot[k].h;
			}
		}
		if (o->hit)
		{
			float h = o->hit / 6.0f;
			d->flash[0] = 1.3f; d->flash[1] = 0.4f + 0.7f * h;
			d->flash[2] = 0.7f * h;
			d->flash[3] = 0.15f + 0.40f * h;
			d->scale = 1 + 0.10f * h;
			d->scaleY = 1 - 0.14f * h;
		}
		if (m->glow[3] > 0)
		{
			float k = 0.8f + 0.2f * sinf (time * 3 + ph);
			if (rx * rx + rz * rz < 220 * 220)
				light (rx, gy + m->glow[3], rz, o->kind == L3D_OBJ_ENERGY
						? 80.0f : 26.0f, m->glow[0] * 2.2f * k,
						m->glow[1] * 2.2f * k, m->glow[2] * 2.2f * k);
			if (o->kind == L3D_OBJ_ENERGY)
				sprite (rx, gy + m->glow[3], rz, 15, m->glow[0] * 0.35f * k,
						m->glow[1] * 0.35f * k, m->glow[2] * 0.35f * k, 0, 0,
						0);
		}
		if (o->kind == L3D_OBJ_CREATURE && o->hit == 6 && frnd () < dt * 200)
		{
			Puff *p = puff (o->x + srnd () * 3, gy + 4 + srnd () * 2,
					o->y + srnd () * 3, 0.6f, 0.35f, 0);
			p->vx = srnd () * 22; p->vz = srnd () * 22;
			p->vy = 8 + srnd () * 10;
			p->grav = 30;
			p->r = 1.5f; p->g = 6; p->b = 3;
		}
	}
	if (bolts > v.lastBolts)
		v.kick = 1;
	v.lastBolts = bolts;
}

static void
weather (float dt, float time)
{
	/* drifting dust, snow, rain or ash, tiled in a box around the camera */
	float d = env.air, T = planet.temperature, box = 64;
	float sun = 0.5f * (env.amb[0] + env.amb[1] + env.amb[2]);
	int rain = planet.liquid == L3D_LIQ_WATER && T > 0 && T < 90
			&& planet.weather >= 4;
	int snow = !rain && T < -20;
	int ash = !rain && T > 140;
	int n = (int) (d * (50 + 75 * planet.weather)), i;
	float wind = 3 + 4 * planet.weather;
	float fall = rain ? 95 : snow ? 5 : ash ? -3 : 1.5f;
	float fade = smooth (120, 40, v.alt);
	(void) dt;

	if (n > 700)
		n = 700;
	if (fade <= 0)
		return;
	for (i = 0; i < n; ++i)
	{
		unsigned h = hash2i (i, 17, 3), h2 = hash2i (i, 71, 4);
		float x = (h & 4095) / 4095.0f * box + time * wind;
		float y = ((h >> 12) & 4095) / 4095.0f * box - time * fall;
		float z = (h2 & 4095) / 4095.0f * box + time * wind * 0.4f;
		float k = ((h2 >> 12) & 255) / 255.0f, e;
		x = fmodf (x - v.x + 40000 * box, box) - box / 2;
		y = fmodf (y - v.camY + 40000 * box, box) - box / 2;
		z = fmodf (z - v.y + 40000 * box, box) - box / 2;
		if (!rain)
		{
			x += sinf (time * 1.3f + i) * 1.2f;
			z += cosf (time * 1.1f + i * 2) * 1.2f;
		}
		e = fade * smooth (32, 20, sqrtf (x * x + z * z))
				* smooth (0.8f, 3, sqrtf (x * x + y * y + z * z));
		if (e <= 0.01f)
			continue;
		if (rain)
		{
			float a[3], b[3];
			a[0] = x; a[1] = v.camY + y; a[2] = z;
			b[0] = x - wind * 0.035f; b[1] = a[1] + 3.2f;
			b[2] = z - wind * 0.014f;
			beam (a, b, 0.045f, sun * 0.5f * e, sun * 0.6f * e, sun * 0.7f * e);
		}
		else if (ash && k > 0.6f)
			sprite (x, v.camY + y, z, 0.10f + 0.1f * k, 5 * e, 1.4f * e,
					0.2f * e, 0, 0, 0);
		else
		{
			float w = snow ? 1.3f : 0.7f;
			sprite (x, v.camY + y, z, (snow ? 0.09f : 0.06f) + 0.08f * k,
					sun * w * e, sun * w * e, sun * w * e, 0.5f * e, 0, 0);
		}
	}
}

static void
updatePuffs (float dt)
{
	int i;
	for (i = 0; i < MAX_PUFFS; ++i)
	{
		Puff *p = &puffs[i];
		float u, a;
		if (p->life <= 0)
			continue;
		p->life -= dt;
		if (p->life <= 0)
			continue;
		p->x += p->vx * dt; p->y += p->vy * dt; p->z += p->vz * dt;
		p->vy -= p->grav * dt;
		u = expf (-p->drag * dt);
		p->vx *= u; p->vy *= u; p->vz *= u;
		p->size += p->grow * dt;
		u = p->life / p->max;
		a = u < 0.8f ? u / 0.8f : (1 - u) / 0.2f;
		a = clampf (a, 0, 1);
		sprite (relX (p->x), p->y, p->z - v.y, p->size,
				p->shape == 1 ? p->r * p->a * a : p->r * a,
				p->shape == 1 ? p->g * p->a * a : p->g * a,
				p->shape == 1 ? p->b * p->a * a : p->b * a, p->a * a,
				p->shape, p->seed * 9);
	}
}

/* thrusters raise dust; more when pushing hard near the ground */
static void
kickDust (float dt, float height, float power)
{
	float s = sinf (v.heading), c = -cosf (v.heading), rate, dust;
	int wet = groundAt (v.x, v.y) <= env.sea + 0.01f
			&& planet.liquid != L3D_LIQ_NONE;
	if (height > 45 || power <= 0)
		return;
	rate = power * 70 * smooth (45, 2, height);
	while (rate * dt > frnd ())
	{
		float a = frnd () * 6.283f, r = 3 + 4 * frnd ();
		float x = v.x + cosf (a) * r + s * 8, z = v.y + sinf (a) * r + c * 8;
		float g = groundAt (x, z);
		Puff *p = puff (x, g + 0.4f, z, 1.0f + frnd (), 0.9f + frnd (), 1);
		int xi = ((int) x % planet.width + planet.width) % planet.width;
		int yi = (int) clampf (z, 0, planet.height - 1.0f);
		const unsigned char *q = &planetRGBA[(yi * planet.width + xi) * 4];
		p->vx = cosf (a) * (10 + 12 * power);
		p->vz = sinf (a) * (10 + 12 * power);
		p->vy = 1.5f + 3 * frnd ();
		p->drag = 1.8f; p->grow = 4.5f;
		dust = 0.55f;
		p->r = (srgb (q[0] / 255.0f) * 0.6f + 0.12f) * dust * 1.7f
				* env.sunCol[0];
		p->g = (srgb (q[1] / 255.0f) * 0.6f + 0.12f) * dust * 1.7f
				* env.sunCol[1];
		p->b = (srgb (q[2] / 255.0f) * 0.6f + 0.12f) * dust * 1.7f
				* env.sunCol[2];
		p->a = wet ? 0.10f : 0.20f;
		rate -= 1 / dt;
		if (rate <= 0)
			break;
	}
}

/* --------------------------------- Camera ------------------------------- */

#define EYE 6.2f
#define ORBIT_ALT 430.0f

static void
moveCamera (float dt, float time, float *plasma, float *white)
{
	float s, c, h, target, k = 1.0f / 1400;
	float pitch, roll, alt, g;

	*plasma = 0;
	*white = 0;
	v.speed = st.speed;
	s = sinf (st.heading);
	c = -cosf (st.heading);

	if (st.phase == L3D_DESCENT)
	{
		/* one long dive, flaring out just above the ground */
		float u = clampf (st.phase_t, 0, 1);
		float e = u * u * 0.55f + u * 0.45f;
		float r = powf (1 - e, 3.0f);
		float away = 210 * r, turn;
		h = ORBIT_ALT * r;
		v.x = st.x - s * away;
		v.y = st.y - c * away;
		v.x = fmodf (v.x + planet.width, (float) planet.width);
		g = groundAt (st.x, st.y);
		alt = h;
		v.camY = g + EYE + h + 30 * smooth (6, 60, h) + 0.0f;
		target = groundAt (v.x, v.y) + EYE;
		if (v.camY < target)
			v.camY = target;
		pitch = mixf (-1.50f, -0.86f, smooth (0.04f, 0.46f, u));
		pitch = mixf (pitch, -0.42f, smooth (0.40f, 0.62f, u));
		pitch = mixf (pitch, 0.0f, smooth (0.66f, 0.98f, u));
		turn = 1 - smooth (0.0f, 0.62f, u);
		v.lookYaw = -0.9f * turn * turn;
		roll = 0.38f * turn * sinf (u * 7 + 0.7f);
		v.pitch = pitch;
		v.roll = roll;
		v.thrust = smooth (0.6f, 0.9f, u) * (1 - smooth (0.97f, 1.0f, u));
		*plasma = clampf (env.air, 0, 1.3f) * smooth (0.22f, 0.36f, u)
				* smooth (0.66f, 0.50f, u);
		v.shake = fmaxf (v.shake, *plasma * 0.85f + v.thrust * 0.12f);
		k = mixf (1.0f / 1400, 2 * PIf / planet.width,
				smooth (45, 330, h));
		if (u > 0.99f && v.touchdown == 0)
			v.touchdown = 1;
		kickDust (dt, h, v.thrust * 1.3f);
	}
	else if (st.phase == L3D_ASCENT)
	{
		float u = clampf (st.phase_t, 0, 1);
		float r = u * u * (0.35f + 0.65f * u);
		h = ORBIT_ALT * 0.85f * r;
		alt = h;
		v.x = fmodf (st.x + s * 170 * r + planet.width,
				(float) planet.width);
		v.y = st.y + c * 170 * r;
		target = groundAt (v.x, v.y) + EYE;
		g = groundAt (st.x, st.y) + EYE + h;
		v.camY = fmaxf (g, target);
		pitch = mixf (0, 0.55f, smooth (0.02f, 0.30f, u));
		pitch = mixf (pitch, -0.95f, smooth (0.42f, 0.90f, u));
		roll = 0.30f * smooth (0.35f, 0.8f, u);
		v.pitch = pitch;
		v.roll = roll;
		v.lookYaw = 0.4f * smooth (0.35f, 1.0f, u);
		v.thrust = 1 - 0.7f * smooth (0.5f, 1, u);
		v.shake = fmaxf (v.shake, 0.55f * (1 - smooth (0.1f, 0.7f, u)));
		k = mixf (1.0f / 1400, 2 * PIf / planet.width,
				smooth (45, 330, h));
		kickDust (dt, h, 1.6f);
	}
	else
	{
		float ahead = st.speed >= 0 ? 1.0f : -1.0f;
		float gf, gb, gl, gr, turn;
		v.x = st.x;
		v.y = st.y;
		alt = 0;
		h = 0;
		/* ride over the terrain on something like springs */
		g = groundAt (v.x, v.y);
		gf = groundAt (v.x + s * 6, v.y + c * 6);
		gb = groundAt (v.x - s * 6, v.y - c * 6);
		gl = groundAt (v.x + c * 4, v.y - s * 4);
		gr = groundAt (v.x - c * 4, v.y + s * 4);
		target = fmaxf (g, (g + gf + gb + gl + gr) / 5)
				+ 0.35f * fabsf (st.speed) / 60 * fmaxf (0, (ahead > 0 ? gf
				: gb) - g) + EYE;
		if (v.touchdown > 0 && v.touchdown < 2)
		{
			v.vy = -9;
			v.shake = fmaxf (v.shake, 0.7f);
			v.touchdown = 2;
		}
		v.vy += ((target - v.camY) * 130 - v.vy * 17) * dt;
		v.camY += v.vy * dt;
		if (v.camY < g + EYE * 0.55f)
			v.camY = g + EYE * 0.55f;
		pitch = atan2f (gf - gb, 12) * 0.60f - st.speed * 0.0004f;
		turn = wrapAngle (st.heading - v.heading) / fmaxf (dt, 0.001f);
		roll = atan2f (gl - gr, 8) * 0.40f
				- clampf (turn, -2.5f, 2.5f) * 0.05f;
		v.pitch = approach (v.pitch, clampf (pitch, -0.45f, 0.45f), 7, dt);
		v.roll = approach (v.roll, clampf (roll, -0.35f, 0.35f), 6, dt);
		v.camY += sinf (time * 1.9f) * 0.0025f;
		v.lookYaw = approach (v.lookYaw, 0, 5, dt);
		v.thrust = approach (v.thrust, clampf (fabsf (st.speed) / 60, 0, 1),
				5, dt);
		if (!st.dead)
			kickDust (dt, 1, v.thrust * 0.45f);
	}
	v.heading = st.heading;
	v.alt = alt;

	/* passing through the cloud deck */
	if (env.clouds > 0.05f)
	{
		float d = (v.camY - env.cloudAlt) / 20;
		*white = expf (-d * d) * clampf (env.clouds * 1.7f, 0, 1) * 0.92f;
	}

	U.world[2] = k;
}

/* ---------------------------------- HUD --------------------------------- */

static void
bar (float x, float y, float w, float h, float frac, float limit, Col c)
{
	int i, n = 24;
	float cw = w / n;
	for (i = 0; i < n; ++i)
	{
		float f = (i + 0.5f) / n;
		Col k = c;
		if (f > frac)
			k.a = f > limit ? 0.03f : 0.13f;
		else
			k.a = 0.95f;
		hudRect (x + i * cw + cw * 0.12f, y, x + (i + 1) * cw - cw * 0.12f,
				y + h, k);
	}
}

static void
screenPanel (float x0, float y0, float x1, float y1)
{
	Col rim = col4 (0.25f, 0.75f, 0.65f, 0.35f);
	hudRect (x0, y0, x1, y1, col4 (0.004f, 0.022f, 0.026f, 0.92f));
	hudLine (x0, y0, x1, y0, 0.0018f, rim);
	hudLine (x1, y0, x1, y1, 0.0018f, rim);
	hudLine (x1, y1, x0, y1, 0.0018f, rim);
	hudLine (x0, y1, x0, y0, 0.0018f, rim);
}

static void
drawHud (float as, float time)
{
	Col green = col4 (0.45f, 1.0f, 0.75f, 0.9f);
	Col dim = col4 (0.40f, 0.95f, 0.75f, 0.45f);
	Col amber = col4 (1.0f, 0.72f, 0.25f, 0.95f);
	Col red = col4 (1.0f, 0.25f, 0.15f, 1.0f);
	float rcx = 0, rcy = -0.785f, rr = 0.182f;
	float lx0 = -as + 0.10f, lx1 = -0.38f, rx0 = 0.38f, rx1 = as - 0.10f;
	float y0 = -0.955f, y1 = -0.665f, mw, mh, mx, my, s, c;
	int i;
	const float range = 135;

	nhv = 0;
	/* ---- radar ---- */
	hudShape (rcx, rcy, rr * 1.07f, rr * 1.07f, 2, 0,
			col4 (0.015f, 0.018f, 0.02f, 1));
	hudShape (rcx, rcy, rr, rr, 2, 0, col4 (0.004f, 0.04f, 0.035f, 1));
	hudShape (rcx, rcy, rr, rr, 3, 0.02f, dim);
	hudShape (rcx, rcy, rr * 0.66f, rr * 0.66f, 3, 0.015f,
			col4 (0.3f, 0.9f, 0.7f, 0.2f));
	hudShape (rcx, rcy, rr * 0.33f, rr * 0.33f, 3, 0.03f,
			col4 (0.3f, 0.9f, 0.7f, 0.2f));
	/* field of view */
	hudLine (rcx, rcy, rcx - rr * 0.72f, rcy + rr * 0.69f, 0.0015f,
			col4 (0.3f, 0.9f, 0.7f, 0.25f));
	hudLine (rcx, rcy, rcx + rr * 0.72f, rcy + rr * 0.69f, 0.0015f,
			col4 (0.3f, 0.9f, 0.7f, 0.25f));
	{
		float a = time * 2.2f;
		for (i = 0; i < 14; ++i)
			hudLine (rcx, rcy, rcx + sinf (a - i * 0.03f) * rr * 0.97f,
					rcy + cosf (a - i * 0.03f) * rr * 0.97f, 0.003f,
					col4 (0.2f, 1, 0.7f, 0.16f * (1 - i / 14.0f)));
	}
	s = sinf (st.heading);
	c = cosf (st.heading);
	if (st.phase == L3D_SURFACE)
	for (i = 0; i < st.num_objects; ++i)
	{
		const L3D_Object *o = &st.objects[i];
		float dx = relX (o->x), dz = o->y - v.y;
		float px = (dx * c + dz * s) / range, py = (dx * s - dz * c) / range;
		float d = sqrtf (px * px + py * py), pulse, z = 0.0085f;
		Col k;
		if (d > 0.95f)
		{
			if (o->kind != L3D_OBJ_ENERGY && !(o->scanned && d < 2.2f))
				continue;
			px *= 0.95f / d; py *= 0.95f / d;
			z *= 0.6f;
		}
		px = rcx + px * rr; py = rcy + py * rr;
		pulse = 0.6f + 0.4f * sinf (time * 6);
		switch (o->kind)
		{
		case L3D_OBJ_MINERAL:
			k = col4 (elemCol[o->sub & 7][0], elemCol[o->sub & 7][1],
					elemCol[o->sub & 7][2], 1);
			z *= 0.75f + 0.25f * o->size;
			{
				float p[4][2] = {{px, py - z}, {px + z, py}, {px, py + z},
						{px - z, py}};
				static const float uv[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};
				hudQuad4 (p, uv, 0, 0, k);
			}
			break;
		case L3D_OBJ_CREATURE:
			hudShape (px, py, z, z, 2, 0, col4 (1, 0.32f, 0.22f, 1));
			break;
		case L3D_OBJ_CANISTER:
			hudShape (px, py, z, z, 2, 0, col4 (0.4f, 1, 0.4f, 1));
			break;
		case L3D_OBJ_ENERGY:
			hudShape (px, py, z * 2.4f, z * 2.4f, 5, 0,
					col4 (1, 1, 1, pulse));
			hudShape (px, py, z, z, 2, 0, col4 (1, 1, 1, 1));
			break;
		case L3D_OBJ_BOLT:
			hudShape (px, py, 0.004f, 0.004f, 2, 0, col4 (0.5f, 1, 0.8f, 1));
			break;
		case L3D_OBJ_LAVA:
			hudShape (px, py, z * 1.6f, z * 1.6f, 5, 0,
					col4 (1, 0.5f, 0.1f, 1));
			break;
		case L3D_OBJ_QUAKE:
			hudShape (px, py, (3 + o->t * 26) / range * rr,
					(3 + o->t * 26) / range * rr, 3, 0.15f, amber);
			break;
		default:
			break;
		}
	}
	{	/* us */
		float p[4][2] = {{rcx - 0.009f, rcy - 0.009f}, {rcx, rcy - 0.004f},
				{rcx + 0.009f, rcy - 0.009f}, {rcx, rcy + 0.013f}};
		static const float uv[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}};
		hudQuad4 (p, uv, 0, 0, green);
	}

	/* ---- left: planet map and crew ---- */
	if (lx1 - lx0 > 0.95f)
		lx0 = lx1 - 0.95f;
	if (rx1 - rx0 > 0.95f)
		rx1 = rx0 + 0.95f;
	screenPanel (lx0, y0, lx1, y1);
	mw = lx1 - lx0 - 0.15f;
	mh = mw * planet.height / planet.width;
	if (mh > 0.26f)
	{
		mh = 0.26f;
		mw = mh * planet.width / planet.height;
	}
	mx = lx0 + 0.014f;
	my = (y0 + y1 - mh) / 2;
	{
		float p[4][2] = {{mx, my}, {mx + mw, my}, {mx + mw, my + mh},
				{mx, my + mh}};
		static const float uv[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
		hudQuad4 (p, uv, 4, 0, col4 (0.55f, 0.6f, 0.58f, 1));
	}
	for (i = 0; i < st.num_objects; ++i)
	{
		const L3D_Object *o = &st.objects[i];
		float px, py, z = 0.006f;
		if (!o->scanned)
			continue;
		px = mx + o->x / planet.width * mw;
		py = my + mh - o->y / planet.height * mh;
		if (o->kind == L3D_OBJ_MINERAL)
			hudShape (px, py, z * (0.8f + 0.25f * o->size),
					z * (0.8f + 0.25f * o->size), 2, 0,
					col4 (elemCol[o->sub & 7][0], elemCol[o->sub & 7][1],
					elemCol[o->sub & 7][2], 1));
		else if (o->kind == L3D_OBJ_CREATURE || o->kind == L3D_OBJ_CANISTER)
			hudShape (px, py, z, z, 2, 0, col4 (1, 0.3f, 0.2f, 1));
		else if (o->kind == L3D_OBJ_ENERGY)
			hudShape (px, py, z * 2, z * 2, 5, 0, col4 (1, 1, 1, 1));
	}
	{
		float px = mx + fmodf (v.x + planet.width, planet.width)
				/ planet.width * mw;
		float py = my + mh - clampf (v.y / planet.height, 0, 1) * mh;
		float z = 0.013f;
		hudLine (px - z * 2, py, px - z * 0.6f, py, 0.002f, col4 (1, 1, 1, 1));
		hudLine (px + z * 2, py, px + z * 0.6f, py, 0.002f, col4 (1, 1, 1, 1));
		hudLine (px, py - z * 2, px, py - z * 0.6f, 0.002f, col4 (1, 1, 1, 1));
		hudLine (px, py + z * 2, px, py + z * 0.6f, 0.002f, col4 (1, 1, 1, 1));
		hudLine (px, py, px + s * z * 1.6f, py + c * z * 1.6f, 0.0022f, amber);
	}
	{	/* crew: one little figure each */
		int n = st.max_crew > 0 ? st.max_crew : 12;
		float x0 = mx + mw + 0.012f, w = (lx1 - 0.010f - x0) / 2;
		float rh = (y1 - y0 - 0.055f) / 6;
		int low = st.crew <= 3 && st.phase != L3D_DESCENT;
		hudText ((x0 + lx1 - 0.010f) / 2, y1 - 0.034f, 0.020f, "CREW", 1, dim);
		for (i = 0; i < n && i < 12; ++i)
		{
			Col k = i < st.crew ? (low ? (sinf (time * 9) > 0 ? red : amber)
					: green) : col4 (0.4f, 0.9f, 0.7f, 0.10f);
			float px = x0 + ((i & 1) + 0.5f) * w, r = 0.0088f;
			float y = y1 - 0.045f - rh * (i / 2 + 1);
			hudShape (px, y + 0.033f, r, r, 2, 0, k);
			hudRect (px - r * 1.05f, y, px + r * 1.05f, y + 0.021f, k);
		}
	}

	/* ---- right: cargo ---- */
	screenPanel (rx0, y0, rx1, y1);
	{
		float x = rx0 + 0.018f, w = rx1 - rx0 - 0.036f, y = y1 - 0.042f;
		float full = st.max_minerals > 0 ? (float) st.max_minerals : 50;
		float cap = fmaxf (full, 50), cw = w / 8;
		int most = 1;
		hudText (x, y, 0.022f, "MINERALS", 0, dim);
		hudPrintf (x + w, y, 0.022f, 2, st.minerals >= st.max_minerals
				&& st.max_minerals ? amber : green, "%d/%d", st.minerals,
				st.max_minerals);
		bar (x, y - 0.033f, w, 0.021f, st.minerals / cap, full / cap, amber);
		y -= 0.075f;
		hudText (x, y, 0.022f, "BIO DATA", 0, dim);
		hudPrintf (x + w, y, 0.022f, 2, green, "%d/%d", st.bio, st.max_bio);
		bar (x, y - 0.033f, w, 0.021f, st.max_bio ? st.bio
				/ (float) st.max_bio : 0, 1, col4 (0.4f, 1, 0.4f, 1));
		y -= 0.046f;
		for (i = 0; i < 8; ++i)
			if (st.amounts[i] > most)
				most = st.amounts[i];
		for (i = 0; i < 8; ++i)
		{
			float bx = x + i * cw + cw * 0.15f, bh = y - 0.012f - y0 - 0.014f;
			Col k = col4 (elemCol[i][0], elemCol[i][1], elemCol[i][2], 0.18f);
			hudRect (bx, y0 + 0.014f, bx + cw * 0.7f, y0 + 0.014f + bh * 0.12f,
					k);
			k.a = 0.95f;
			if (st.amounts[i])
				hudRect (bx, y0 + 0.014f, bx + cw * 0.7f, y0 + 0.014f
						+ bh * (0.12f + 0.88f * st.amounts[i] / most), k);
		}
	}

	/* ---- projected on the glass ---- */
	{	/* compass */
		float deg = fmodf (st.heading * 180 / PIf + 720, 360), y = 0.80f;
		int d;
		for (d = -50; d <= 50; d += 1)
		{
			int a = ((int) floorf (deg) + d + 720) % 360;
			float px = (d - (deg - floorf (deg))) * 0.0095f, al;
			if (a % 5)
				continue;
			al = 0.75f * smooth (0.48f, 0.25f, fabsf (px));
			hudLine (px, y, px, y + (a % 15 ? 0.010f : 0.020f), 0.0016f,
					col4 (0.45f, 1, 0.75f, al));
			if (a % 45 == 0)
			{
				static const char *nm[8] = {"N", "NE", "E", "SE", "S", "SW",
						"W", "NW"};
				hudText (px, y + 0.032f, 0.024f, nm[a / 45], 1,
						col4 (0.6f, 1, 0.8f, al * 1.2f));
			}
		}
		hudLine (-0.010f, y - 0.022f, 0, y - 0.006f, 0.002f, green);
		hudLine (0.010f, y - 0.022f, 0, y - 0.006f, 0.002f, green);
	}
	if (st.phase == L3D_SURFACE && !st.dead)
	{	/* gunsight; it opens as the gun recharges */
		float g = st.fire_ready ? 0.017f : 0.027f, cy = 0.0f;
		Col k = st.fire_ready ? col4 (0.5f, 1, 0.8f, 0.85f)
				: col4 (1, 0.7f, 0.3f, 0.6f);
		cy = tanf (-v.pitch) * 1.43f * 0.92f - 0.03f;
		for (i = 0; i < 4; ++i)
		{
			float a = i * PIf / 2 + PIf / 4;
			hudLine (cosf (a) * g, cy + sinf (a) * g, cosf (a) * (g + 0.016f),
					cy + sinf (a) * (g + 0.016f), 0.002f, k);
		}
		hudShape (0, cy, 0.0028f, 0.0028f, 2, 0, k);
	}
	if (st.phase != L3D_SURFACE)
	{
		float x = -as * 0.60f, y = 0.60f, a;
		int up = st.phase == L3D_ASCENT;
		a = clampf (up ? st.phase_t * 4 : (1 - st.phase_t) * 9, 0, 1)
				* clampf (up ? 9 : st.phase_t * 12, 0, 1);
		green.a *= a;
		dim.a *= a;
		hudText (x, y, 0.036f, planet.name, 0, green);
		hudText (x, y - 0.055f, 0.022f, up ? "RETURNING TO ORBIT"
				: v.alt > 300 ? "LANDER AWAY" : v.alt > 40 ? env.air > 0
				? "ATMOSPHERIC ENTRY" : "POWERED DESCENT" : "FINAL APPROACH", 0, dim);
		hudPrintf (x, y - 0.115f, 0.026f, 0, green, "ALTITUDE %6.1f KM",
				v.alt * 0.42f);
		if (!up)
		{
			hudPrintf (x, y - 0.165f, 0.022f, 0, dim, "SURFACE  %d^C",
					(int) planet.temperature);
			hudPrintf (x, y - 0.205f, 0.022f, 0, dim, "GRAVITY  %.2f G",
					planet.gravity / 100);
			hudPrintf (x, y - 0.245f, 0.022f, 0, planet.weather >= 4 ? amber
					: dim, "WEATHER  CLASS %d", (int) planet.weather + 1);
			hudPrintf (x, y - 0.285f, 0.022f, 0, planet.tectonics >= 4 ? amber
					: dim, "TECTONICS CLASS %d", (int) planet.tectonics + 1);
		}
	}
	if (v.textAge < 2.2f)
	{
		float a = smooth (2.2f, 1.4f, v.textAge), y = 0.30f + v.textAge * 0.03f;
		hudText (0, y, 0.042f, v.text, 1, col4 (1, 0.95f, 0.7f, a));
	}
	if (st.dead && st.phase == L3D_SURFACE && sinf (time * 11) > -0.2f)
		hudText (0, 0.1f, 0.07f, "SIGNAL LOST", 1, red);
	else if (st.crew <= 3 && st.crew > 0 && st.phase == L3D_SURFACE
			&& sinf (time * 7) > 0)
		hudText (0, 0.62f, 0.030f, "CREW CRITICAL", 1, red);
}

/* --------------------------------- Frame -------------------------------- */

static void
bloomPass (void)
{
	int i;
	GLint t;

	G.Disable (GL_BLEND);
	G.UseProgram (prDown);
	t = G.GetUniformLocation (prDown, "uTexel");
	for (i = 0; i < NUM_BLOOM; ++i)
	{
		int w = i ? bloomW[i - 1] : bufW, h = i ? bloomH[i - 1] : bufH;
		G.BindFramebuffer (GL_FRAMEBUFFER, fboBloom[i]);
		G.Viewport (0, 0, bloomW[i], bloomH[i]);
		bindTex (6, i ? texBloom[i - 1] : texHDR);
		G.Uniform4f (t, 1.0f / w, 1.0f / h, i ? 0 : 1.15f, 0);
		fullscreen ();
	}
	G.UseProgram (prUp);
	t = G.GetUniformLocation (prUp, "uTexel");
	G.Enable (GL_BLEND);
	G.BlendFunc (GL_ONE, GL_ONE);
	for (i = NUM_BLOOM - 1; i > 0; --i)
	{
		G.BindFramebuffer (GL_FRAMEBUFFER, fboBloom[i - 1]);
		G.Viewport (0, 0, bloomW[i - 1], bloomH[i - 1]);
		bindTex (6, texBloom[i]);
		G.Uniform4f (t, 1.0f / bloomW[i], 1.0f / bloomH[i], 0, 0);
		fullscreen ();
	}
	G.Disable (GL_BLEND);
}

static void
set3 (float *d, const float *s, float w)
{
	d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = w;
}

static void
renderScene (int w, int h, float dt, float time)
{
	float as = (float) w / h, plasma, white, fov = 1.22f, sh, shx, shy;
	M4 view, proj, rot, sv;
	int i, lvl;
	GLint lg, lh;
	float holeX = 0, holeZ = 0, holeS = 0;

	numQuakes = 0;
	v.shake = approach (v.shake, 0, 5, dt);
	v.flash = approach (v.flash, 0, 9, dt);
	moveCamera (dt, time, &plasma, &white);

	/* moods */
	if (st.damage && !st.shield_hit && st.damage > v.lastDamage)
		v.damage = 1, v.shake = fmaxf (v.shake, 0.8f);
	if (st.damage && st.shield_hit && st.damage > v.lastDamage)
		v.shield = 1;
	v.lastDamage = st.damage;
	v.damage = approach (v.damage, 0, 4.5f, dt);
	v.shield = approach (v.shield, 0, 5, dt);
	v.kick = approach (v.kick, 0, 14, dt);
	v.gone = st.dead ? v.gone + dt : 0;
	v.dead = approach (v.dead, st.dead ? 1 : 0, 1.6f, dt);
	if (st.text_id != v.textId)
	{
		v.textId = st.text_id;
		memcpy (v.text, st.text, sizeof (v.text));
		v.textAge = 0;
	}
	v.textAge += dt;

	sh = v.shake;
	shx = sh * (sinf (time * 61) + sinf (time * 43 + 1)) * 0.0055f;
	shy = sh * (sinf (time * 53 + 2) + sinf (time * 71)) * 0.0055f;

	/* world to view */
	rot = m4Mul (m4Rotate (-(v.pitch + shy + v.kick * 0.006f
			+ v.dead * 0.16f), 1, 0, 0),
			m4Rotate (st.heading + v.lookYaw + shx, 0, 1, 0));
	rot = m4Mul (m4Rotate (-(v.roll + v.dead * 0.38f), 0, 0, 1), rot);
	view = m4Mul (rot, m4Translate (0, -(v.camY - v.dead * 2.6f), 0));
	proj = m4Persp (fov + plasma * 0.06f, as, 0.35f, 2600);
	{	/* tilt the optical axis: the dashboard covers the lower part */
		M4 shift = m4Translate (0, 0.10f, 0);
		proj = m4Mul (shift, proj);
	}
	for (i = 0; i < 3; ++i)
	{	/* rows of the rotation */
		camRight[i] = rot.m[i * 4];
		camUp[i] = rot.m[i * 4 + 1];
	}
	camPos[0] = camPos[2] = 0;
	camPos[1] = v.camY;

	memcpy (U.vp, m4Mul (proj, view).m, 64);
	memcpy (U.invVP, m4Inverse (m4Mul (proj, rot)).m, 64);
	U.cam[0] = v.x; U.cam[1] = v.y; U.cam[2] = v.camY; U.cam[3] = time;
	U.world[0] = (float) planet.width; U.world[1] = (float) planet.height;
	U.world[3] = env.sea;
	set3 (U.sun, env.sun, env.sunPower);
	set3 (U.sunCol, env.sunCol, mixf (1 - clampf (env.air * 1.5f, 0, 1), 1,
			smooth (60, 260, v.camY)));
	set3 (U.zenith, env.zenith, clampf (env.air, 0, 1.5f));
	set3 (U.horizon, env.horizon, env.fog);
	set3 (U.amb, env.amb, v.alt);
	U.liq[0] = (float) planet.liquid; U.liq[1] = env.heat;
	U.liq[2] = env.clouds; U.liq[3] = env.cloudAlt;
	U.misc[0] = env.frost; U.misc[1] = env.cracks;

	npv = 0;
	buildScene (dt, time);
	scatterRocks ();
	updatePuffs (dt);
	weather (dt, time);
	U.misc[2] = v.flash;

	{	/* sun's view of the surroundings */
		const float R = 115, D = 260;
		float *s = env.sun, r[3], u[3], l;
		r[0] = -s[2]; r[1] = 0; r[2] = s[0];
		l = sqrtf (r[0] * r[0] + r[2] * r[2]);
		r[0] /= l; r[2] /= l;
		u[0] = s[1] * r[2]; u[1] = s[2] * r[0] - s[0] * r[2];
		u[2] = -s[1] * r[0];
		sv = m4Ident ();
		for (i = 0; i < 3; ++i)
		{
			sv.m[i * 4] = r[i] / R;
			sv.m[i * 4 + 1] = u[i] / R;
			sv.m[i * 4 + 2] = -s[i] / D;
		}
		sv = m4Mul (sv, m4Translate (0, -(v.camY - EYE), 0));
		memcpy (U.shadowVP, sv.m, 64);
	}
	G.BindBuffer (GL_UNIFORM_BUFFER, uboFrame);
	G.BufferSubData (GL_UNIFORM_BUFFER, 0, sizeof (U), &U);

	bindTex (0, texNoise);
	bindTex (1, texNormal);
	bindTex (3, texColor);
	bindTex (9, texLand);
	bindTex (4, texHeight);

	/* shadows */
	G.Enable (GL_DEPTH_TEST);
	G.DepthFunc (GL_LEQUAL);
	G.DepthMask (GL_TRUE);
	G.Disable (GL_BLEND);
	G.Disable (GL_CULL_FACE);
	G.BindFramebuffer (GL_FRAMEBUFFER, fboShadow);
	G.Viewport (0, 0, SHADOW_SIZE, SHADOW_SIZE);
	G.Clear (GL_DEPTH_BUFFER_BIT);
	if (v.alt < 150)
	{
		G.Enable (GL_POLYGON_OFFSET_FILL);
		G.PolygonOffset (1.5f, 2);
		useObjectProgram (prShadow);
		drawItems (1);
		drawRocks (1);
		G.Disable (GL_POLYGON_OFFSET_FILL);
	}
	bindTex (2, texShadow);

	/* the world */
	G.BindFramebuffer (GL_FRAMEBUFFER, fboMS);
	G.Viewport (0, 0, w, h);
	G.ClearColor (0, 0, 0, 1);
	G.Clear (GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	useObjectProgram (prObject);
	drawItems (0);
	drawRocks (0);

	G.UseProgram (prTerrain);
	lg = G.GetUniformLocation (prTerrain, "uGrid");
	lh = G.GetUniformLocation (prTerrain, "uHole");
	G.BindVertexArray (vaoGrid);
	for (lvl = 0; lvl < GRID_LEVELS; ++lvl)
	{
		float sp = GRID_BASE * (1 << lvl), snapTo = sp * 2;
		float ox = floorf (v.x / snapTo) * snapTo - v.x;
		float oz = floorf (v.y / snapTo) * snapTo - v.y;
		G.Uniform4f (lg, ox, oz, sp, GRID_N / 2.0f);
		G.Uniform4f (lh, holeX, holeZ, holeS, 0);
		G.DrawElements (GL_TRIANGLES, gridIndices, GL_UNSIGNED_INT, NULL);
		holeX = ox;
		holeZ = oz;
		holeS = (GRID_N / 2 - 4) * sp;
	}

	G.UseProgram (prSky);
	G.DepthMask (GL_FALSE);
	fullscreen ();

	if (npv)
	{
		G.Enable (GL_BLEND);
		G.BlendFunc (GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		G.UseProgram (prPart);
		G.BindVertexArray (vaoPart);
		G.BindBuffer (GL_ARRAY_BUFFER, vboPart);
		G.BufferData (GL_ARRAY_BUFFER, sizeof (PartVert) * npv, pv,
				GL_STREAM_DRAW);
		G.DrawArrays (GL_TRIANGLES, 0, npv);
		G.Disable (GL_BLEND);
	}
	G.DepthMask (GL_TRUE);
	G.Disable (GL_DEPTH_TEST);

	G.BindFramebuffer (GL_READ_FRAMEBUFFER, fboMS);
	G.BindFramebuffer (GL_DRAW_FRAMEBUFFER, fboHDR);
	G.BlitFramebuffer (0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT,
			GL_NEAREST);

	bloomPass ();

	/* on with the cockpit */
	v.cockX = approach (v.cockX, shx * 0.9f, 30, dt);
	v.cockY = approach (v.cockY, shy * 0.9f - v.vy * 0.0011f
			+ v.kick * 0.004f, 20, dt);
	{
		float inFade = st.phase == L3D_DESCENT ? smooth (0, 0.05f, st.phase_t)
				: st.phase == L3D_ASCENT ? smooth (1, 0.93f, st.phase_t)
				: v.gone > 0 ? smooth (3.6f, 2.6f, v.gone) : 1;
		int ov = overlayOn;
		float stat = st.dead ? clampf (v.gone * 0.5f, 0, 1) : 0;
		G.BindFramebuffer (GL_FRAMEBUFFER, fboLDR);
		G.Viewport (0, 0, w, h);
		G.UseProgram (prFinal);
		bindTex (6, texHDR);
		bindTex (7, texBloom[0]);
		bindTex (8, texBloom[NUM_BLOOM - 1]);
		G.Uniform4f (G.GetUniformLocation (prFinal, "uView"), as, time,
				inFade, v.cockY);
		G.Uniform4f (G.GetUniformLocation (prFinal, "uFx"), v.damage,
				v.shield, white, stat);
		G.Uniform4f (G.GetUniformLocation (prFinal, "uFx2"), plasma, v.cockX,
				v.dead, ov ? 0.65f : 0);
		G.Uniform4f (G.GetUniformLocation (prFinal, "uWhite"),
				env.amb[0] + env.sunCol[0] * 0.55f,
				env.amb[1] + env.sunCol[1] * 0.55f,
				env.amb[2] + env.sunCol[2] * 0.55f, 0);
		fullscreen ();

		hudPx = 2.0f / h;
		drawHud (as, time);
		G.Enable (GL_BLEND);
		G.BlendFunc (GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		G.UseProgram (prHud);
		{	/* a dying ship's instruments flicker */
			float f = inFade * (ov ? 0.5f : 1);
			if (st.dead)
				f *= sinf (time * 90) * sinf (time * 37) > -0.3f ? 1 : 0.35f;
			G.Uniform4f (G.GetUniformLocation (prHud, "uHud"), as, v.cockX,
					v.cockY, f);
		}
		G.BindVertexArray (vaoHud);
		G.BindBuffer (GL_ARRAY_BUFFER, vboHud);
		G.BufferData (GL_ARRAY_BUFFER, sizeof (HudVert) * nhv, hv,
				GL_STREAM_DRAW);
		G.DrawArrays (GL_TRIANGLES, 0, nhv);
		G.Disable (GL_BLEND);
	}
}

const void *
L3D_RenderFrame (int out_w, int out_h, double now, int *rw, int *rh)
{
	static double start;
	static int glReady;
	float dt, time;
	int w, h, i, j, fresh = 0;
	SDL_Window *prevWin;
	SDL_GLContext prevCtx;
	const void *result = NULL;
	double t0, t1;

	if (!L3D_IsActive () || numSnaps == 0)
		return NULL;
	if (now <= 0)
		now = nowSeconds ();

	prevWin = SDL_GL_GetCurrentWindow ();
	prevCtx = SDL_GL_GetCurrentContext ();
	if (!glReady)
	{
		if (!initGL ())
		{
			SDL_AtomicSet (&broken, 1);
			SDL_GL_MakeCurrent (prevWin, prevCtx);
			return NULL;
		}
		pv = malloc (sizeof (PartVert) * MAX_PART_VERTS);
		hv = malloc (sizeof (HudVert) * MAX_HUD_VERTS);
		glReady = 1;
	}
	SDL_GL_MakeCurrent (glWindow, glContext);

	SDL_LockMutex (lock);
	if (bakedSerial != planetSerial)
	{
		setupEnvironment ();
		bakePlanet ();
		bakedSerial = planetSerial;
		memset (&v, 0, sizeof (v));
		memset (puffs, 0, sizeof (puffs));
		v.textAge = 99;
		v.textId = snap[1].text_id;
		v.heading = snap[1].heading;
		v.camY = groundAt (snap[1].x, snap[1].y) + EYE;
		start = now;
		lastFrame = now - 0.016;
		fresh = 1;
		renderScale = 1;
		avgFrameMs = 8;
	}
	for (i = 0; i < 3; ++i)
		if (planet.creatures[i] >= 0)
			upload (&gCreature[planet.creatures[i]],
					creatureModel[planet.creatures[i]]);
	if (planet.energy >= 0)
		upload (&gEnergy[planet.energy], energyModel[planet.energy]);
	for (i = 0; i < 8; ++i)
		for (j = 0; j < 3; ++j)
			upload (&gMineral[i][j], mineralModel[i][j]);
	for (i = 0; i < 4; ++i)
		upload (&gRock[i], rockModel[i]);
	upload (&gCanister, canisterModel);
	interpolate (now);
	SDL_UnlockMutex (lock);

	dt = clampf ((float) (now - lastFrame), 0.0005f, 0.05f);
	lastFrame = now;
	time = (float) (now - start) + 10;

	/* keep the frame rate up on slower machines */
	w = out_w;
	h = out_h;
	if (h > 1600)
	{
		w = (int) (w * 1600.0 / h);
		h = 1600;
	}
	w = (int) (w * renderScale) & ~3;
	h = (int) (h * renderScale) & ~1;
	resizeBuffers (w < 64 ? 64 : w, h < 64 ? 64 : h);
	w = bufW;
	h = bufH;

	t0 = nowSeconds ();
	renderScene (w, h, dt, time);

	/* Read back asynchronously: show the frame before this one */
	G.BindFramebuffer (GL_READ_FRAMEBUFFER, fboLDR);
	G.PixelStorei (GL_PACK_ALIGNMENT, 4);
	G.BindBuffer (GL_PIXEL_PACK_BUFFER, pbo[pboIndex]);
	G.ReadPixels (0, 0, w, h, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, NULL);
	if (pboFilled > 0)
	{
		void *p;
		G.BindBuffer (GL_PIXEL_PACK_BUFFER, pbo[(pboIndex + 2) % 3]);
		p = G.MapBufferRange (GL_PIXEL_PACK_BUFFER, 0,
				(GLsizeiptr) w * h * 4, GL_MAP_READ_BIT);
		if (p)
		{
			memcpy (outPixels, p, (size_t) w * h * 4);
			G.UnmapBuffer (GL_PIXEL_PACK_BUFFER);
			result = outPixels;
		}
	}
	G.BindBuffer (GL_PIXEL_PACK_BUFFER, 0);
	pboIndex = (pboIndex + 1) % 3;
	if (pboFilled < 2)
		++pboFilled;
	t1 = nowSeconds ();

	if (!fresh)
	{
		avgFrameMs = mixf (avgFrameMs, (float) (t1 - t0) * 1000, 0.06f);
		if (avgFrameMs > 17 && renderScale > 0.5f)
		{
			renderScale *= 0.85f;
			avgFrameMs = 12;
		}
	}
	SDL_GL_MakeCurrent (prevWin, prevCtx);
	if (result)
		SDL_AtomicSet (&ready, 1);
	*rw = outW;
	*rh = outH;
	return result;
}

void
L3D_Shutdown (void)
{
	SDL_AtomicSet (&active, 0);
	if (glContext)
	{
		SDL_GL_DeleteContext (glContext);
		glContext = NULL;
		SDL_AtomicSet (&broken, 1);
	}
	if (glWindow)
	{
		SDL_DestroyWindow (glWindow);
		glWindow = NULL;
	}
}

#else  /* SDL 1: no 3D view */

int L3D_Enabled (void) { return 0; }
int L3D_Wanted (void) { return 0; }
int L3D_Ready (void) { return 0; }
void L3D_SetEnabled (int on) { (void) on; }
void L3D_Begin (const L3D_Planet *p) { (void) p; }
void L3D_Update (const L3D_State *s) { (void) s; }
void L3D_End (void) {}
void L3D_SetOverlay (int x, int y, int w, int h)
{
	(void) x; (void) y; (void) w; (void) h;
}
void L3D_ClearOverlay (void) {}
int L3D_IsActive (void) { return 0; }
int L3D_GetOverlay (int r[4]) { (void) r; return 0; }
const void *L3D_RenderFrame (int a, int b, double c, int *d, int *e)
{
	(void) a; (void) b; (void) c; (void) d; (void) e;
	return 0;
}
void L3D_Shutdown (void) {}

#endif
