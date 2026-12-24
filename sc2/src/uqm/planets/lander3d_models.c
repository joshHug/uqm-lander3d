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

/* Models for the 3D planet lander view.
 *
 * Everything is sculpted from a handful of blended primitives (a signed
 * distance field), which is turned into a smooth mesh with surface nets.
 * The shapes follow the original lander sprites. Models face -Z, X is to
 * the right, Y is up with the ground at 0, and one unit is one pixel of the
 * original sprites.
 */

#include "lander3d.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct { float x, y, z; } V3;

static inline V3 v3 (float x, float y, float z) { V3 r = {x, y, z}; return r; }
static inline V3 sub3 (V3 a, V3 b) { return v3 (a.x-b.x, a.y-b.y, a.z-b.z); }
static inline V3 add3 (V3 a, V3 b) { return v3 (a.x+b.x, a.y+b.y, a.z+b.z); }
static inline V3 mul3 (V3 a, float s) { return v3 (a.x*s, a.y*s, a.z*s); }
static inline float dot3 (V3 a, V3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static inline float len3 (V3 a) { return sqrtf (dot3 (a, a)); }
static inline V3 cross3 (V3 a, V3 b)
{
	return v3 (a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x);
}
static inline V3 norm3 (V3 a)
{
	float l = len3 (a);
	return l > 1e-9f ? mul3 (a, 1.0f / l) : v3 (0, 1, 0);
}
static inline float clampf (float x, float a, float b)
{
	return x < a ? a : x > b ? b : x;
}

/* ------------------------------ Materials ------------------------------ */

enum { M_MATTE, M_SKIN, M_WET, M_METAL, M_GLOW, M_GLASS, M_FUR, M_STONE };

static const unsigned char matTab[][4] =
{
	/* gloss, metal, emissive, grain */
	{ 30,   0,   0,  60},
	{ 90,   0,   0, 110},
	{210,   0,   0,  30},
	{150, 220,   0,  40},
	{ 60,   0, 255,   0},
	{250,  40,  20,   0},
	{ 10,   0,   0, 255},
	{ 40,   0,   0, 200},
};

/* --------------------------- Sculpting kit ----------------------------- */

enum { P_ELL, P_CAP, P_BOX, P_TOR, P_CYL };
enum { OP_ADD, OP_CUT, OP_PAINT };

typedef struct
{
	int type, op, mat;
	V3 a, b;
	float r0, r1, k;
	unsigned col;
	/* bounding sphere */
	V3 c;
	float br;
} Prim;

#define MAX_PRIMS 96

static L3D_Model *cur;
static Prim prims[MAX_PRIMS];
static int numPrims;
static float curK;      /* blend radius */
static int curOp;
static int curRes;
static L3D_Anim curAnim;

static void finishPart (void);

static void
begin (void)
{
	cur = calloc (1, sizeof (*cur));
	numPrims = 0;
	curK = 0.5f;
	curOp = OP_ADD;
	curRes = 56;
	memset (&curAnim, 0, sizeof (curAnim));
}

static L3D_Model *
end (float radius)
{
	L3D_Model *m = cur;
	finishPart ();
	m->radius = radius;
	cur = NULL;
	return m;
}

static void
part (void)
{
	finishPart ();
	memset (&curAnim, 0, sizeof (curAnim));
	curK = 0.5f;
	curOp = OP_ADD;
	curRes = 56;
}

static void
setAnim (L3D_Anim *an, int mode, float px, float py, float pz,
		float ax, float ay, float az, float amp, float freq, float phase)
{
	V3 a = norm3 (v3 (ax, ay, az));
	an->mode = mode;
	an->pivot[0] = px; an->pivot[1] = py; an->pivot[2] = pz;
	an->axis[0] = a.x; an->axis[1] = a.y; an->axis[2] = a.z;
	an->amp = amp; an->freq = freq; an->phase = phase;
}

/* start a new animated part */
static void
apart (int mode, float px, float py, float pz, float ax, float ay, float az,
		float amp, float freq, float phase)
{
	part ();
	setAnim (&curAnim, mode, px, py, pz, ax, ay, az, amp, freq, phase);
}

static void
root (int mode, float px, float py, float pz, float ax, float ay, float az,
		float amp, float freq, float phase)
{
	setAnim (&cur->root, mode, px, py, pz, ax, ay, az, amp, freq, phase);
}

static Prim *
newPrim (int type, unsigned col, int mat)
{
	Prim *p = &prims[numPrims < MAX_PRIMS - 1 ? numPrims++ : numPrims];
	memset (p, 0, sizeof (*p));
	p->type = type;
	p->op = curOp;
	p->mat = mat;
	p->col = col;
	p->k = curK;
	return p;
}

static void
ell (float x, float y, float z, float rx, float ry, float rz,
		unsigned col, int mat)
{
	Prim *p = newPrim (P_ELL, col, mat);
	p->a = v3 (x, y, z);
	p->b = v3 (rx, ry, rz);
	p->c = p->a;
	p->br = fmaxf (rx, fmaxf (ry, rz));
}

static void
ball (float x, float y, float z, float r, unsigned col, int mat)
{
	ell (x, y, z, r, r, r, col, mat);
}

static void
cap (float x0, float y0, float z0, float x1, float y1, float z1,
		float r0, float r1, unsigned col, int mat)
{
	Prim *p = newPrim (P_CAP, col, mat);
	p->a = v3 (x0, y0, z0);
	p->b = v3 (x1, y1, z1);
	p->r0 = r0;
	p->r1 = r1;
	p->c = mul3 (add3 (p->a, p->b), 0.5f);
	p->br = len3 (sub3 (p->a, p->b)) * 0.5f + fmaxf (r0, r1);
}

static void
box (float x, float y, float z, float hx, float hy, float hz, float round,
		unsigned col, int mat)
{
	Prim *p = newPrim (P_BOX, col, mat);
	p->a = v3 (x, y, z);
	p->b = v3 (hx, hy, hz);
	p->r0 = round;
	p->c = p->a;
	p->br = len3 (p->b);
}

/* torus around the Y axis; axis 0: X, 1: Y, 2: Z */
static void
tor (float x, float y, float z, int axis, float R, float r,
		unsigned col, int mat)
{
	Prim *p = newPrim (P_TOR, col, mat);
	p->a = v3 (x, y, z);
	p->b.x = (float) axis;
	p->r0 = R;
	p->r1 = r;
	p->c = p->a;
	p->br = R + r;
}

/* cylinder along an axis: h is half the height */
static void
cyl (float x, float y, float z, int axis, float h, float r, float round,
		unsigned col, int mat)
{
	Prim *p = newPrim (P_CYL, col, mat);
	p->a = v3 (x, y, z);
	p->b = v3 ((float) axis, h, round);
	p->r0 = r;
	p->c = p->a;
	p->br = sqrtf (h * h + r * r);
}

static float
primDist (const Prim *p, V3 q)
{
	V3 d = sub3 (q, p->a);

	switch (p->type)
	{
		case P_ELL:
		{
			V3 n = v3 (d.x / p->b.x, d.y / p->b.y, d.z / p->b.z);
			V3 m = v3 (n.x / p->b.x, n.y / p->b.y, n.z / p->b.z);
			float k0 = len3 (n), k1 = len3 (m);
			if (k1 < 1e-6f)
				return -fminf (p->b.x, fminf (p->b.y, p->b.z));
			return k0 * (k0 - 1.0f) / k1;
		}
		case P_CAP:
		{
			V3 ba = sub3 (p->b, p->a);
			float l = dot3 (ba, ba);
			float h = l > 0 ? clampf (dot3 (d, ba) / l, 0, 1) : 0;
			return len3 (sub3 (d, mul3 (ba, h)))
					- (p->r0 + (p->r1 - p->r0) * h);
		}
		case P_BOX:
		{
			float qx = fabsf (d.x) - p->b.x + p->r0;
			float qy = fabsf (d.y) - p->b.y + p->r0;
			float qz = fabsf (d.z) - p->b.z + p->r0;
			V3 o = v3 (fmaxf (qx, 0), fmaxf (qy, 0), fmaxf (qz, 0));
			return len3 (o) + fminf (fmaxf (qx, fmaxf (qy, qz)), 0) - p->r0;
		}
		case P_TOR:
		{
			float t, u;
			if (p->b.x < 0.5f)
				t = sqrtf (d.y * d.y + d.z * d.z), u = d.x;
			else if (p->b.x < 1.5f)
				t = sqrtf (d.x * d.x + d.z * d.z), u = d.y;
			else
				t = sqrtf (d.x * d.x + d.y * d.y), u = d.z;
			t -= p->r0;
			return sqrtf (t * t + u * u) - p->r1;
		}
		case P_CYL:
		{
			float t, u, dx, dy, ox, oy;
			if (p->b.x < 0.5f)
				t = sqrtf (d.y * d.y + d.z * d.z), u = d.x;
			else if (p->b.x < 1.5f)
				t = sqrtf (d.x * d.x + d.z * d.z), u = d.y;
			else
				t = sqrtf (d.x * d.x + d.y * d.y), u = d.z;
			dx = t - p->r0 + p->b.z;
			dy = fabsf (u) - p->b.y + p->b.z;
			ox = fmaxf (dx, 0);
			oy = fmaxf (dy, 0);
			return sqrtf (ox * ox + oy * oy) + fminf (fmaxf (dx, dy), 0)
					- p->b.z;
		}
	}
	return 1e9f;
}

typedef struct { float r, g, b, m[4]; } Shade;

static float
field (V3 q, Shade *out)
{
	float d = 1e9f;
	int i, j;

	for (i = 0; i < numPrims; ++i)
	{
		const Prim *p = &prims[i];
		float e;

		if (p->op == OP_PAINT && !out)
			continue;
		if (p->op == OP_ADD && !out
				&& len3 (sub3 (q, p->c)) - p->br > d + p->k)
			continue; /* too far to matter */

		e = primDist (p, q);
		if (p->op == OP_ADD)
		{
			float h = d > 1e8f ? 1.0f
					: clampf (0.5f + 0.5f * (d - e) / p->k, 0, 1);
			d = (d > 1e8f ? e : d + (e - d) * h) - p->k * h * (1 - h);
			if (out)
			{
				float w = clampf ((h - 0.5f) * 3.0f + 0.5f, 0, 1);
				const unsigned char *m = matTab[p->mat];
				out->r += (((p->col >> 16) & 255) - out->r) * w;
				out->g += (((p->col >> 8) & 255) - out->g) * w;
				out->b += ((p->col & 255) - out->b) * w;
				for (j = 0; j < 4; ++j)
					out->m[j] += (m[j] - out->m[j]) * w;
			}
		}
		else if (p->op == OP_CUT)
		{
			float h = clampf (0.5f - 0.5f * (d + e) / p->k, 0, 1);
			d = d + (-e - d) * h + p->k * h * (1 - h);
			if (out && h > 0.4f)
			{
				const unsigned char *m = matTab[p->mat];
				out->r = (p->col >> 16) & 255;
				out->g = (p->col >> 8) & 255;
				out->b = p->col & 255;
				for (j = 0; j < 4; ++j)
					out->m[j] = m[j];
			}
		}
		else if (e < 0.05f)
		{
			const unsigned char *m = matTab[p->mat];
			out->r = (p->col >> 16) & 255;
			out->g = (p->col >> 8) & 255;
			out->b = p->col & 255;
			for (j = 0; j < 4; ++j)
				out->m[j] = m[j];
		}
	}
	return d;
}

static void
addPart (L3D_Vertex *v, int nv, unsigned *idx, int ni)
{
	L3D_Part *pt;

	if (cur->num_parts >= L3D_MAX_PARTS)
	{
		free (v);
		free (idx);
		return;
	}
	pt = &cur->parts[cur->num_parts++];
	pt->verts = v;
	pt->num_verts = nv;
	pt->indices = idx;
	pt->num_indices = ni;
	pt->anim = curAnim;
}

/* Naive surface nets */
static void
finishPart (void)
{
	V3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
	float cell, maxExt;
	int nx, ny, nz, i, x, y, z;
	float *f;
	int *vi;
	L3D_Vertex *verts;
	unsigned *idx;
	int nv = 0, ni = 0, capV = 4096, capI = 24576;
	const int B = 6;
	int bx, by, bz;

	if (!numPrims)
		return;

	for (i = 0; i < numPrims; ++i)
	{
		const Prim *p = &prims[i];
		V3 a, b;
		if (p->op != OP_ADD)
			continue;
		switch (p->type)
		{
			case P_ELL:
			case P_BOX:
				a = sub3 (p->a, p->b);
				b = add3 (p->a, p->b);
				break;
			case P_CAP:
				a = v3 (fminf (p->a.x - p->r0, p->b.x - p->r1),
						fminf (p->a.y - p->r0, p->b.y - p->r1),
						fminf (p->a.z - p->r0, p->b.z - p->r1));
				b = v3 (fmaxf (p->a.x + p->r0, p->b.x + p->r1),
						fmaxf (p->a.y + p->r0, p->b.y + p->r1),
						fmaxf (p->a.z + p->r0, p->b.z + p->r1));
				break;
			default:
			{
				V3 e;
				float across = p->type == P_TOR ? p->r0 + p->r1 : p->r0;
				float along = p->type == P_TOR ? p->r1 : p->b.y;
				e = v3 (across, across, across);
				if (p->b.x < 0.5f)
					e.x = along;
				else if (p->b.x < 1.5f)
					e.y = along;
				else
					e.z = along;
				a = sub3 (p->a, e);
				b = add3 (p->a, e);
				break;
			}
		}
		lo = v3 (fminf (lo.x, a.x), fminf (lo.y, a.y), fminf (lo.z, a.z));
		hi = v3 (fmaxf (hi.x, b.x), fmaxf (hi.y, b.y), fmaxf (hi.z, b.z));
	}
	maxExt = fmaxf (hi.x - lo.x, fmaxf (hi.y - lo.y, hi.z - lo.z));
	cell = maxExt / curRes;
	lo = sub3 (lo, v3 (cell * 2.3f, cell * 2.3f, cell * 2.3f));
	hi = add3 (hi, v3 (cell * 2.3f, cell * 2.3f, cell * 2.3f));
	nx = (int) ((hi.x - lo.x) / cell) + 2;
	ny = (int) ((hi.y - lo.y) / cell) + 2;
	nz = (int) ((hi.z - lo.z) / cell) + 2;

	f = malloc (sizeof (float) * nx * ny * nz);
	vi = malloc (sizeof (int) * nx * ny * nz);
	verts = malloc (sizeof (*verts) * capV);
	idx = malloc (sizeof (*idx) * capI);
#define AT(x,y,z) ((((z) * ny) + (y)) * nx + (x))

	/* Sample the field, skipping blocks far from the surface */
	for (bz = 0; bz < nz; bz += B)
	for (by = 0; by < ny; by += B)
	for (bx = 0; bx < nx; bx += B)
	{
		int ex = bx + B < nx ? bx + B : nx;
		int ey = by + B < ny ? by + B : ny;
		int ez = bz + B < nz ? bz + B : nz;
		float half = B * 0.5f * cell;
		V3 c = v3 (lo.x + bx * cell + half, lo.y + by * cell + half,
				lo.z + bz * cell + half);
		float d = field (c, NULL);
		int far = fabsf (d) > half * 1.7321f * 1.6f + cell * 2;

		for (z = bz; z < ez; ++z)
		for (y = by; y < ey; ++y)
		for (x = bx; x < ex; ++x)
			f[AT (x, y, z)] = far ? d : field (v3 (lo.x + x * cell,
					lo.y + y * cell, lo.z + z * cell), NULL);
	}

	/* One vertex per cell that the surface passes through */
	for (z = 0; z < nz; ++z)
	for (y = 0; y < ny; ++y)
	for (x = 0; x < nx; ++x)
	{
		static const int edge[12][2] = {
			{0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},
			{0,4},{1,5},{2,6},{3,7}};
		float v[8];
		int mask = 0, n = 0;
		V3 s = {0, 0, 0}, g;
		Shade sh;
		L3D_Vertex *o;
		float e;

		vi[AT (x, y, z)] = -1;
		if (x == nx - 1 || y == ny - 1 || z == nz - 1)
			continue;
		for (i = 0; i < 8; ++i)
		{
			v[i] = f[AT (x + (i & 1), y + ((i >> 1) & 1), z + (i >> 2))];
			if (v[i] < 0)
				mask |= 1 << i;
		}
		if (mask == 0 || mask == 255)
			continue;
		for (i = 0; i < 12; ++i)
		{
			int a = edge[i][0], b = edge[i][1];
			float t;
			if (((mask >> a) & 1) == ((mask >> b) & 1))
				continue;
			t = v[a] / (v[a] - v[b]);
			s.x += (a & 1) + t * ((b & 1) - (a & 1));
			s.y += ((a >> 1) & 1) + t * (((b >> 1) & 1) - ((a >> 1) & 1));
			s.z += (a >> 2) + t * ((b >> 2) - (a >> 2));
			++n;
		}
		s = mul3 (s, 1.0f / n);
		s = v3 (lo.x + (x + s.x) * cell, lo.y + (y + s.y) * cell,
				lo.z + (z + s.z) * cell);

		e = cell * 0.35f;
		g = v3 (field (v3 (s.x + e, s.y, s.z), NULL)
					- field (v3 (s.x - e, s.y, s.z), NULL),
				field (v3 (s.x, s.y + e, s.z), NULL)
					- field (v3 (s.x, s.y - e, s.z), NULL),
				field (v3 (s.x, s.y, s.z + e), NULL)
					- field (v3 (s.x, s.y, s.z - e), NULL));
		g = norm3 (g);

		if (nv == capV)
			verts = realloc (verts, sizeof (*verts) * (capV *= 2));
		o = &verts[nv];
		memset (&sh, 0, sizeof (sh));
		/* pull onto the surface; keeps small features crisp */
		s = sub3 (s, mul3 (g, clampf (field (s, &sh), -cell, cell) * 0.8f));
		/* average the colours nearby, or boundaries look like stairs */
		for (i = 0; i < 8; ++i)
		{
			Shade t;
			float w = cell * 0.42f;
			int j;
			memset (&t, 0, sizeof (t));
			field (v3 (s.x + (i & 1 ? w : -w), s.y + (i & 2 ? w : -w),
					s.z + (i & 4 ? w : -w)), &t);
			sh.r += t.r; sh.g += t.g; sh.b += t.b;
			for (j = 0; j < 4; ++j)
				sh.m[j] += t.m[j];
		}
		sh.r /= 9; sh.g /= 9; sh.b /= 9;
		for (i = 0; i < 4; ++i)
			sh.m[i] /= 9;
		o->pos[0] = s.x; o->pos[1] = s.y; o->pos[2] = s.z;
		o->nrm[0] = g.x; o->nrm[1] = g.y; o->nrm[2] = g.z;
		o->col[0] = (unsigned char) sh.r;
		o->col[1] = (unsigned char) sh.g;
		o->col[2] = (unsigned char) sh.b;
		o->col[3] = 255;
		for (i = 0; i < 4; ++i)
			o->mat[i] = (unsigned char) sh.m[i];
		vi[AT (x, y, z)] = nv++;
	}

	/* One quad per grid edge that crosses the surface */
	for (z = 1; z < nz - 1; ++z)
	for (y = 1; y < ny - 1; ++y)
	for (x = 1; x < nx - 1; ++x)
	{
		float a = f[AT (x, y, z)];
		int ax;
		for (ax = 0; ax < 3; ++ax)
		{
			float b = ax == 0 ? f[AT (x + 1, y, z)]
					: ax == 1 ? f[AT (x, y + 1, z)] : f[AT (x, y, z + 1)];
			int q[4];
			if ((a < 0) == (b < 0))
				continue;
			if (ax == 0)
			{
				q[0] = vi[AT (x, y - 1, z - 1)]; q[1] = vi[AT (x, y, z - 1)];
				q[2] = vi[AT (x, y, z)]; q[3] = vi[AT (x, y - 1, z)];
			}
			else if (ax == 1)
			{
				q[0] = vi[AT (x - 1, y, z - 1)]; q[1] = vi[AT (x - 1, y, z)];
				q[2] = vi[AT (x, y, z)]; q[3] = vi[AT (x, y, z - 1)];
			}
			else
			{
				q[0] = vi[AT (x - 1, y - 1, z)]; q[1] = vi[AT (x, y - 1, z)];
				q[2] = vi[AT (x, y, z)]; q[3] = vi[AT (x - 1, y, z)];
			}
			if (q[0] < 0 || q[1] < 0 || q[2] < 0 || q[3] < 0)
				continue;
			if (ni + 6 > capI)
				idx = realloc (idx, sizeof (*idx) * (capI *= 2));
			if (a < 0)
			{
				idx[ni++] = q[0]; idx[ni++] = q[1]; idx[ni++] = q[2];
				idx[ni++] = q[0]; idx[ni++] = q[2]; idx[ni++] = q[3];
			}
			else
			{
				idx[ni++] = q[0]; idx[ni++] = q[2]; idx[ni++] = q[1];
				idx[ni++] = q[0]; idx[ni++] = q[3]; idx[ni++] = q[2];
			}
		}
	}
#undef AT
	free (f);
	free (vi);
	numPrims = 0;
	addPart (verts, nv, idx, ni);
}

/* An eyeball looking towards (dx,dy,dz) */
static void
eye (float x, float y, float z, float r, float dx, float dy, float dz,
		unsigned white, unsigned pupil)
{
	V3 d = norm3 (v3 (dx, dy, dz));
	part ();
	curRes = 48;
	ball (x, y, z, r, white, M_WET);
	curOp = OP_PAINT;
	ball (x + d.x * r, y + d.y * r, z + d.z * r, r * 0.62f, pupil, M_WET);
	ball (x + d.x * r, y + d.y * r, z + d.z * r, r * 0.34f, 0x050505, M_WET);
	part ();
}

/* wavy tentacle or tail */
static void
tentacle (float x, float y, float z, float yaw, float pitch, float len,
		float r, float curl, float droop, unsigned col, int mat)
{
	const int n = 7;
	int i;
	for (i = 0; i < n; ++i)
	{
		float s = len / n;
		float nx = x + sinf (yaw) * cosf (pitch) * s;
		float ny = y + sinf (pitch) * s;
		float nz = z - cosf (yaw) * cosf (pitch) * s;
		cap (x, y, z, nx, ny, nz, r * (1 - (float) i / (n + 1)),
				r * (1 - (float) (i + 1) / (n + 1)), col, mat);
		x = nx; y = ny; z = nz;
		yaw += curl;
		pitch += droop;
	}
}

/* ------------------------------ Creatures ------------------------------ */

L3D_Model *
L3D_BuildCreature (int type)
{
	int i;
	float a;

	begin ();
	switch (type)
	{
	case 0: /* Roto-Dendron: a flower whose head turns */
		cap (0, 0, 0, 0.3f, 9, 0, 0.45f, 0.35f, 0x1c8a1c, M_SKIN);
		for (i = 0; i < 5; ++i)
		{
			a = i * 1.257f;
			ell (sinf (a) * 2.2f, 1.3f + (i & 1) * 1.6f, cosf (a) * 2.2f,
					0.5f + 1.7f * fabsf (sinf (a)), 0.25f,
					0.5f + 1.7f * fabsf (cosf (a)), 0x18a018, M_SKIN);
		}
		apart (L3D_ANIM_SPIN, 0.3f, 9, 0, 0, 1, 0, 1, 1.6f, 0);
		for (i = 0; i < 6; ++i)
		{
			a = i * 1.0472f;
			ell (0.3f + sinf (a) * 1.8f, 9, cosf (a) * 1.8f, 1.25f, 0.45f,
					1.25f, i & 1 ? 0xff5510 : 0xe01818, M_SKIN);
		}
		ball (0.3f, 9.3f, 0, 1.1f, 0xffd020, M_GLOW);
		return end (4);

	case 1: /* Macrocillia: a big pulsing disc with a star inside */
		apart (L3D_ANIM_PULSE, 0, 0, 0, 0, 1, 0, 0.06f, 2.2f, 0);
		ell (0, 1.2f, 0, 7.6f, 2.4f, 7.6f, 0x9a1060, M_WET);
		curK = 0.8f;
		tor (0, 2.6f, 0, 1, 6.3f, 1.3f, 0xc020c0, M_WET);
		curOp = OP_CUT;
		ell (0, 5.2f, 0, 5.0f, 2.9f, 5.0f, 0xc01010, M_WET);
		apart (L3D_ANIM_SPIN, 0, 0, 0, 0, 1, 0, 1, 0.7f, 0);
		curK = 0.6f;
		for (i = 0; i < 5; ++i)
		{
			a = i * 1.2566f;
			cap (0, 2.5f, 0, sinf (a) * 3.6f, 2.9f, cosf (a) * 3.6f, 1.0f,
					0.35f, 0xff7a18, M_GLOW);
		}
		for (i = 0; i < 16; ++i)
		{
			if (i % 8 == 0)
			{
				apart (L3D_ANIM_SWING, 0, 1, 0, 1, 0, i ? 1 : -1, 0.07f, 3,
						i);
				curK = 0.2f;
			}
			a = i * 0.3927f;
			cap (sinf (a) * 7, 2, cosf (a) * 7, sinf (a) * 9.3f, 4.6f,
					cosf (a) * 9.3f, 0.35f, 0.12f, 0xe060e0, M_SKIN);
		}
		return end (8);

	case 2: /* Splort Wort: mound that spits seeds */
		curK = 1.2f;
		ell (0, 1.5f, 0, 7, 4.4f, 6.6f, 0x5a3008, M_SKIN);
		tor (0, 5.4f, 0, 1, 2.2f, 0.9f, 0x7a4410, M_SKIN);
		for (i = 0; i < 6; ++i)
		{
			a = i * 1.0472f + 0.4f;
			ell (sinf (a) * 4.6f, 3.6f, cosf (a) * 4.6f, 1.6f, 1.5f, 1.6f,
					0x187018, M_WET);
		}
		curOp = OP_CUT;
		ball (0, 6.6f, 0, 2.0f, 0x100400, M_WET);
		for (i = 0; i < 3; ++i)
		{
			apart (L3D_ANIM_HOP, 0, 0, 0, i - 1.0f, 2.2f, i == 1 ? 1 : -0.6f,
					8, 1.7f, i * 1.1f);
			curRes = 20;
			ball ((i - 1) * 0.7f, 5.0f, 0, 1.0f, 0xff3030, M_WET);
		}
		return end (7);

	case 3: /* Whackin' Bush: spiny clubs on whipping branches */
		curK = 0.8f;
		cap (0, 0, 0, 0, 7, 0, 1.1f, 0.8f, 0x7a4a10, M_STONE);
		for (i = 0; i < 5; ++i)
		{
			a = i * 1.257f;
			cap (0, 1, 0, sinf (a) * 4, 0, cosf (a) * 4, 0.8f, 0.3f,
					0x6a3c0c, M_STONE);
		}
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			int j;
			apart (L3D_ANIM_SWING, 0, 6, 0, 0.3f, 0, 1, 0.75f, 2.6f,
					i * 2.4f);
			curK = 0.7f;
			cap (0, 6, 0, s * 4, 9, 0, 0.75f, 0.55f, 0x7a4a10, M_STONE);
			cap (s * 4, 9, 0, s * 5, 14, 0, 0.55f, 0.45f, 0x7a4a10, M_STONE);
			ball (s * 5, 17, 0, 3.3f, 0x20c020, M_SKIN);
			curK = 0.25f;
			for (j = 0; j < 22; ++j)
			{
				float y = 1 - 2 * (j + 0.5f) / 22, r = sqrtf (1 - y * y);
				float b = j * 2.39996f;
				cap (s * 5 + cosf (b) * r * 3, 17 + y * 3, sinf (b) * r * 3,
						s * 5 + cosf (b) * r * 4.9f, 17 + y * 4.9f,
						sinf (b) * r * 4.9f, 0.4f, 0.06f, 0xd0ffd0, M_SKIN);
			}
		}
		return end (5);

	case 4: /* Slot Machine Tree: spinning reels on a striped pot */
		cyl (0, 3.4f, 0, 1, 3.4f, 4.4f, 0.6f, 0x0a5a20, M_WET);
		curK = 0.2f;
		for (i = 0; i < 12; ++i)
		{
			a = i * 0.5236f;
			cap (sinf (a) * 4.4f, 0.4f, cosf (a) * 4.4f, sinf (a) * 4.4f,
					6.4f, cosf (a) * 4.4f, 0.42f, 0.42f, 0x20d040, M_WET);
		}
		cyl (0, 11, 0, 1, 5, 1.2f, 0.3f, 0x603808, M_STONE);
		cyl (0, 16.2f, 0, 1, 0.7f, 5.6f, 0.5f, 0x18a030, M_WET);
		for (i = 0; i < 2; ++i)
		{
			int j;
			apart (L3D_ANIM_SPIN, 0, 0, 0, 0, i ? 1 : -1, 0, 1,
					3.5f - i, 0);
			curK = 0.25f;
			cyl (0, 9 + i * 4.2f, 0, 1, 1.8f, 5.4f, 0.4f, 0x8a6010, M_METAL);
			for (j = 0; j < 6; ++j)
			{
				a = j * 1.0472f;
				ball (sinf (a) * 5.2f, 9 + i * 4.2f, cosf (a) * 5.2f, 1.15f,
						j & 1 ? 0xffe020 : 0xf0f0ff, M_GLOW);
			}
		}
		return end (6);

	case 5: /* Neon Worm */
		root (L3D_ANIM_BOB, 0, 0, 0, 0, 1, 0, 0.3f, 3, 0);
		for (i = 0; i < 6; ++i)
		{
			float r = 3.6f - fabsf (i - 2.0f) * 0.55f;
			apart (L3D_ANIM_BOB, 0, 0, 0, 1, 0.35f, 0, 1.1f, 4, -i * 0.9f);
			curRes = 26;
			curK = 0.4f;
			ball (0, r, -7 + i * 2.9f, r, 0x1028e0, M_WET);
			tor (0, r, -7 + i * 2.9f, 2, r * 0.86f, 0.75f, 0x20ff50, M_GLOW);
		}
		eye (-1.6f, 4.6f, -9.4f, 0.8f, -0.4f, 0.2f, -1, 0xffffff, 0x20a020);
		eye (1.6f, 4.6f, -9.4f, 0.8f, 0.4f, 0.2f, -1, 0xffffff, 0x20a020);
		cur->glow[0] = 0.1f; cur->glow[1] = 0.8f; cur->glow[2] = 0.4f;
		cur->glow[3] = 4;
		return end (6);

	case 6: /* Stiletto Urchin */
		root (L3D_ANIM_HOP, 0, 0, 0, 0, 1, 0, 0.6f, 3, 0);
		ball (0, 5.5f, 0, 4, 0xb06808, M_WET);
		curOp = OP_PAINT;
		ball (0, 8.6f, -1.5f, 2.6f, 0xffe030, M_GLOW);
		for (i = 0; i < 2; ++i)
		{
			int j;
			apart (L3D_ANIM_PULSE, 0, 5.5f, 0, 0, 1, 0, 0.12f, 3.3f,
					i * 3.1f);
			curK = 0.15f;
			curRes = 56;
			for (j = i; j < 44; j += 2)
			{
				float y = 1 - 2 * (j + 0.5f) / 44, r = sqrtf (1 - y * y);
				float b = j * 2.39996f;
				cap (cosf (b) * r * 3.5f, 5.5f + y * 3.5f, sinf (b) * r * 3.5f,
						cosf (b) * r * 8.6f, 5.5f + y * 8.0f, sinf (b) * r * 8.6f,
						0.45f, 0.05f, 0xd8f0ff, M_WET);
			}
		}
		return end (6);

	case 7: /* Deluxe Blob */
		apart (L3D_ANIM_PULSE, 0, 0, 0, 0, 1, 0, 0.13f, 3, 0);
		curK = 2.2f;
		ell (0, 2.2f, 0, 4.6f, 2.9f, 4.2f, 0x9080ff, M_GLASS);
		ell (1.6f, 4.6f, -1, 2.4f, 2.4f, 2.4f, 0xc0b8ff, M_GLASS);
		ell (-2.6f, 1.6f, -2.4f, 2.2f, 1.6f, 2.2f, 0xe040f0, M_GLASS);
		ell (2.4f, 1.3f, 2.6f, 2.2f, 1.4f, 2.2f, 0xe040f0, M_GLASS);
		apart (L3D_ANIM_ORBIT, 0, 0, 0, 0, 1, 0, 0.7f, 1.8f, 0);
		curRes = 20;
		ball (0.4f, 5.6f, -2.2f, 1.1f, 0xffffff, M_GLOW);
		return end (5);

	case 8: /* Glowing Medusa: floats, with waving arms */
		root (L3D_ANIM_BOB, 0, 0, 0, 0, 1, 0, 1.3f, 1.5f, 0);
		curK = 1;
		ell (0, 13, 0, 7.2f, 6.2f, 7.2f, 0x0a4a80, M_WET);
		for (i = 0; i < 14; ++i)
		{
			float y = 0.95f - 1.3f * (i + 0.5f) / 14, r = sqrtf (1 - y * y);
			float b = i * 2.39996f;
			ell (cosf (b) * r * 6.6f, 13 + y * 5.7f, sinf (b) * r * 6.6f,
					1.3f, 1.0f, 1.3f, 0x60e8ff, M_GLOW);
		}
		for (i = 0; i < 10; ++i)
		{
			a = i * 0.6283f;
			apart (L3D_ANIM_SWING, sinf (a) * 6, 11, -cosf (a) * 6,
					cosf (a), 0, sinf (a), 0.3f, 2, i * 0.9f);
			curRes = 32;
			curK = 0.4f;
			tentacle (sinf (a) * 6, 11, -cosf (a) * 6, a, -0.5f, 12, 0.95f,
					0.28f, -0.05f, 0x90a0ff, M_WET);
		}
		cur->glow[0] = 0.15f; cur->glow[1] = 0.6f; cur->glow[2] = 0.9f;
		cur->glow[3] = 12;
		return end (9);

	case 9: /* Carousel Beast: striped drum with a ring of eyes */
		root (L3D_ANIM_SPIN, 0, 0, 0, 0, 1, 0, 1, 0.9f, 0);
		curRes = 60;
		curK = 0.3f;
		cyl (0, 8, 0, 1, 6, 7.4f, 1, 0x103a90, M_WET);
		for (i = 0; i < 14; ++i)
		{
			a = i * 0.4488f;
			cap (sinf (a) * 7.4f, 2.4f, cosf (a) * 7.4f, sinf (a) * 7.4f,
					13.6f, cosf (a) * 7.4f, 0.75f, 0.75f, 0x18c828, M_WET);
		}
		cyl (0, 14.8f, 0, 1, 1.5f, 8.6f, 1.2f, 0x0c7a18, M_SKIN);
		for (i = 0; i < 5; ++i)
		{
			a = i * 1.2566f;
			eye (sinf (a) * 6.2f, 16.6f, -cosf (a) * 6.2f, 2.5f, sinf (a),
					-0.1f, -cosf (a), 0xf8f8f8, 0x208020);
		}
		for (i = 0; i < 8; ++i)
		{
			a = i * 0.7854f;
			apart (L3D_ANIM_BOB, 0, 0, 0, 0, 1, 0, 0.9f, 6, i * 1.6f);
			curRes = 14;
			ell (sinf (a) * 6.2f, 1.5f, cosf (a) * 6.2f, 1.4f, 1.2f, 1.4f,
					0xf0d020, M_WET);
		}
		return end (9);

	case 10: /* Mysterious Bees */
		root (L3D_ANIM_BOB, 0, 0, 0, 0, 1, 0, 1, 2, 0);
		for (i = 0; i < 9; ++i)
		{
			float bx = 0, by = 5 + (i * 37 % 10) * 0.9f, bz = 0;
			float r = 3 + (i * 53 % 7) * 0.8f;
			apart (L3D_ANIM_ORBIT, 0, 0, 0, sinf (i * 2.1f) * 0.5f,
					i & 1 ? 1 : -1, cosf (i * 1.7f) * 0.5f, r,
					2.4f + (i * 29 % 10) * 0.22f, i * 0.698f);
			curRes = 26;
			curK = 0.12f;
			ell (bx, by, bz, 0.75f, 0.7f, 1.25f, 0xf8c810, M_FUR);
			ell (bx, by, bz + 0.3f, 0.79f, 0.74f, 0.25f, 0x201000, M_FUR);
			ell (bx, by, bz + 1, 0.65f, 0.6f, 0.25f, 0x201000, M_FUR);
			ball (bx, by + 0.1f, bz - 1.25f, 0.5f, 0x301800, M_WET);
			ell (bx - 1.5f, by + 0.9f, bz, 1.3f, 0.15f, 0.7f, 0xc8e0ff,
					M_GLASS);
			ell (bx + 1.5f, by + 0.9f, bz, 1.3f, 0.15f, 0.7f, 0xc8e0ff,
					M_GLASS);
		}
		return end (7);

	case 11: /* Hopping Blobby */
		root (L3D_ANIM_HOP, 0, 0, 0, 0, 1, 0, 4, 4, 0);
		apart (L3D_ANIM_PULSE, 0, 0, 0, 0, 1, 0, 0.14f, 8, 0);
		curK = 1;
		ball (0, 2.8f, 0, 2.8f, 0x10b818, M_WET);
		ell (1, 4.4f, 0.5f, 1.4f, 1.2f, 1.4f, 0x50e850, M_WET);
		ell (-1.8f, 0.7f, -1, 1.2f, 0.7f, 1.4f, 0x0c8010, M_WET);
		ell (1.8f, 0.7f, -1, 1.2f, 0.7f, 1.4f, 0x0c8010, M_WET);
		return end (3);

	case 12: /* Blood Monkey */
		root (L3D_ANIM_HOP, 0, 0, 0, 0, 1, 0, 1.4f, 5, 0);
		curK = 1;
		ell (0, 5.2f, 0.4f, 2.3f, 3.2f, 2.0f, 0xd01010, M_FUR);
		ell (0, 9.6f, -0.5f, 2.6f, 2.5f, 2.3f, 0xe01818, M_FUR);
		ell (0, 9.1f, -2.3f, 1.7f, 1.6f, 0.9f, 0xffe8e0, M_SKIN);
		ell (-2.7f, 10, 0, 0.9f, 1.1f, 0.5f, 0xff7070, M_SKIN);
		ell (2.7f, 10, 0, 0.9f, 1.1f, 0.5f, 0xff7070, M_SKIN);
		curOp = OP_CUT;
		curK = 0.2f;
		ell (0, 8.2f, -3.2f, 0.9f, 0.4f, 0.6f, 0x200000, M_WET);
		eye (-0.8f, 10.2f, -2.9f, 0.6f, -0.1f, 0, -1, 0xffffe0, 0x402000);
		eye (0.8f, 10.2f, -2.9f, 0.6f, 0.1f, 0, -1, 0xffffe0, 0x402000);
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			apart (L3D_ANIM_SWING, s * 2, 7.4f, 0, 1, 0, 0, 0.8f, 5,
					i * 3.14f);
			curRes = 26;
			cap (s * 2, 7.2f, 0, s * 4.6f, 4.8f, -0.8f, 0.8f, 0.65f,
					0xc01010, M_FUR);
			cap (s * 4.6f, 4.8f, -0.8f, s * 4.4f, 2.2f, -2.2f, 0.65f, 0.7f,
					0xb00c0c, M_FUR);
			apart (L3D_ANIM_WALK, s * 1.2f, 3, 0, 1, 0, 0, 0.8f, 9,
					i * 3.14f);
			curRes = 26;
			cap (s * 1.2f, 3, 0.4f, s * 1.8f, 0.6f, 0, 0.9f, 0.7f, 0xb00c0c,
					M_FUR);
			ell (s * 1.9f, 0.5f, -0.8f, 0.8f, 0.5f, 1.4f, 0x700808, M_SKIN);
		}
		apart (L3D_ANIM_SWING, 0, 3.5f, 2, 0, 1, 0, 0.5f, 3, 0);
		tentacle (0, 3.5f, 1.8f, 3.14f, 0.1f, 9, 0.5f, 0.12f, 0.28f,
				0xc01010, M_FUR);
		return end (4);

	case 13: /* Yompin Yiminy: big green ape-lizard */
		root (L3D_ANIM_HOP, 0, 0, 0, 0, 1, 0, 1.6f, 5, 0);
		curRes = 56;
		curK = 2;
		ell (0, 9, 0.8f, 5.2f, 6.2f, 4.3f, 0x0c6a18, M_SKIN);
		ell (0, 8, -2.6f, 3.2f, 4.2f, 1.8f, 0x4cb850, M_SKIN);
		ell (0, 16.5f, -1, 3.7f, 3.4f, 3.6f, 0x0e7c1c, M_SKIN);
		ell (0, 15.4f, -4, 2.5f, 1.7f, 2.3f, 0x149428, M_SKIN);
		curOp = OP_CUT;
		curK = 0.3f;
		ell (0, 14.8f, -5.8f, 2.0f, 0.55f, 1.8f, 0x300808, M_WET);
		curOp = OP_ADD;
		curK = 0.8f;
		tentacle (0, 5, 4, 3.14f, -0.25f, 13, 2.1f, 0.12f, 0.08f, 0x0a5a14,
				M_SKIN);
		eye (-1.7f, 18, -3.6f, 1.05f, -0.2f, 0, -1, 0xd8f0ff, 0x2060ff);
		eye (1.7f, 18, -3.6f, 1.05f, 0.2f, 0, -1, 0xd8f0ff, 0x2060ff);
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			int j;
			apart (L3D_ANIM_SWING, s * 4.6f, 13, 0, 1, 0, s * 0.4f, 0.8f, 5,
					i * 3.14f);
			curK = 0.8f;
			cap (s * 4.2f, 12.6f, 0, s * 8.6f, 9.5f, -1, 2.2f, 1.6f,
					0x0c6a18, M_SKIN);
			cap (s * 8.6f, 9.5f, -1, s * 8, 4.6f, -4, 1.6f, 1.7f, 0x0e7c1c,
					M_SKIN);
			for (j = -1; j < 2; ++j)
				cap (s * 8 + j * 1.1f, 4, -4.6f, s * 8 + j * 1.5f, 2.8f,
						-6.4f, 0.5f, 0.1f, 0xf0e030, M_WET);
			apart (L3D_ANIM_WALK, s * 3, 5, 0, 1, 0, 0, 0.7f, 8, i * 3.14f);
			curK = 0.8f;
			cap (s * 2.8f, 5.4f, 0.6f, s * 4, 1.5f, 0, 2.3f, 1.5f, 0x0a5c14,
					M_SKIN);
			ell (s * 4.2f, 1, -1.6f, 1.8f, 1, 2.8f, 0x0c6a18, M_SKIN);
			for (j = -1; j < 2; ++j)
				cap (s * 4.2f + j * 1.1f, 0.7f, -3.8f, s * 4.2f + j * 1.3f,
						0.4f, -5.2f, 0.45f, 0.1f, 0xf0e030, M_WET);
		}
		return end (8);

	case 14: /* Amorphous Trandicula */
		root (L3D_ANIM_PULSE, 0, 0, 0, 0, 1, 0, 0.07f, 2.4f, 0);
		curRes = 52;
		curK = 2.5f;
		ell (0, 6, 0, 7, 6, 6.4f, 0xd01010, M_WET);
		ell (3, 3, 3, 5, 3.4f, 5, 0xb00808, M_WET);
		ell (-4, 2.6f, -3, 4.4f, 3, 4.4f, 0xc00c0c, M_WET);
		for (i = 0; i < 5; ++i)
		{
			a = i * 1.2566f + 0.3f;
			apart (L3D_ANIM_SWING, 0, 7, 0, cosf (a), 0.4f, sinf (a), 0.3f,
					2 + i * 0.27f, i * 1.9f);
			curRes = 30;
			curK = 1.8f;
			cap (sinf (a) * 3, 7, cosf (a) * 3, sinf (a) * 8,
					12 + (i & 1) * 4, cosf (a) * 7, 2.7f, 2.0f, 0xd81414,
					M_WET);
			ball (sinf (a) * 8.6f, 13.4f + (i & 1) * 4, cosf (a) * 7.6f, 2.7f,
					0xff5050, M_WET);
		}
		return end (9);

	case 15: /* Crazy Weasel: all ears and teeth */
		root (L3D_ANIM_HOP, 0, 0, 0, 0, 1, 0, 1.8f, 8, 0);
		curK = 1;
		ell (0, 5, 0, 4.2f, 3.9f, 3.6f, 0x8a5210, M_FUR);
		ell (0, 4.1f, -2.6f, 3, 2.2f, 1.7f, 0xb07028, M_FUR);
		curOp = OP_CUT;
		curK = 0.2f;
		ell (0, 3.4f, -4.6f, 2.5f, 1.2f, 1.6f, 0x180404, M_WET);
		curOp = OP_ADD;
		curK = 0.08f;
		for (i = 0; i < 5; ++i)
		{
			box (-1.7f + i * 0.85f, 4.2f, -3.95f, 0.34f, 0.5f, 0.22f, 0.12f,
					0xffffff, M_WET);
			box (-1.7f + i * 0.85f, 2.7f, -3.85f, 0.34f, 0.5f, 0.22f, 0.12f,
					0xffffff, M_WET);
		}
		eye (-1.5f, 6.8f, -2.8f, 1.25f, 0.25f, -0.1f, -1, 0xffffff, 0x101010);
		eye (1.5f, 6.8f, -2.8f, 1.25f, -0.25f, -0.1f, -1, 0xffffff, 0x101010);
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			apart (L3D_ANIM_SWING, s * 2.6f, 8, 0, 0, 0, 1, 0.18f, 9, i);
			curK = 0.3f;
			ell (s * 4.8f, 10.4f, 0.2f, 3, 3, 0.7f, 0xf0a0a0, M_SKIN);
			ell (s * 4.8f, 10.4f, -0.4f, 2.1f, 2.1f, 0.5f, 0xd07878, M_SKIN);
			apart (L3D_ANIM_WALK, s * 2, 2, 0, 1, 0, 0, 0.9f, 16, i * 3.14f);
			curRes = 22;
			ell (s * 2.2f, 0.9f, -0.8f, 1.3f, 0.9f, 2.2f, 0x6a3c08, M_FUR);
		}
		return end (5);

	case 16: /* Merry Whumpet: one-eyed frog in red trousers */
		root (L3D_ANIM_HOP, 0, 0, 0, 0, 1, 0, 3, 7, 0);
		curK = 0.8f;
		ell (0, 5.4f, 0, 3.4f, 2.9f, 2.9f, 0x18a828, M_WET);
		ell (0, 3.3f, 0, 2.5f, 1.3f, 2.2f, 0xd81818, M_MATTE);
		eye (0, 6, -2.1f, 1.7f, 0, 0.1f, -1, 0xffffff, 0x203080);
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			apart (L3D_ANIM_SWING, s * 2.8f, 5.6f, 0, 0, 0, 1, 0.7f, 7,
					i * 3.14f);
			curRes = 26;
			cap (s * 2.8f, 5.6f, 0, s * 5.6f, 7.8f, 0, 0.65f, 0.4f, 0x18b030,
					M_WET);
			cap (s * 5.6f, 7.8f, 0, s * 6.6f, 9.4f, -0.4f, 0.4f, 0.65f,
					0x30d848, M_WET);
			apart (L3D_ANIM_WALK, s * 1.4f, 3, 0, 1, 0, 0, 0.8f, 14,
					i * 3.14f);
			curRes = 26;
			cap (s * 1.4f, 3, 0, s * 2.8f, 0.8f, 0, 1.0f, 0.6f, 0xd81818,
					M_MATTE);
			ell (s * 3, 0.5f, -0.9f, 0.9f, 0.45f, 1.7f, 0xe02020, M_WET);
		}
		return end (4);

	case 17: /* Fungal Squid */
		root (L3D_ANIM_BOB, 0, 0, 0, 0, 1, 0, 1, 2.6f, 0);
		curK = 1;
		ell (0, 9.4f, 0, 5.6f, 4.6f, 5.6f, 0xb818c0, M_WET);
		ell (0, 6.6f, 0, 6.1f, 1.4f, 6.1f, 0x801088, M_WET);
		for (i = 0; i < 9; ++i)
		{
			float b = i * 2.39996f, r = 1.5f + i * 0.42f;
			ell (cosf (b) * r, 13.6f - i * 0.38f, sinf (b) * r, 0.9f, 0.6f,
					0.9f, 0xffa0ff, M_GLOW);
		}
		ell (0, 5, 0, 3.2f, 2.4f, 3.2f, 0x50107a, M_WET);
		eye (-1.7f, 5.2f, -2.8f, 1.0f, -0.2f, 0, -1, 0xfff080, 0x400060);
		eye (1.7f, 5.2f, -2.8f, 1.0f, 0.2f, 0, -1, 0xfff080, 0x400060);
		for (i = 0; i < 8; ++i)
		{
			a = i * 0.7854f + 0.39f;
			apart (L3D_ANIM_SWING, sinf (a) * 2, 4, -cosf (a) * 2, cosf (a),
					0.7f, sinf (a), 0.32f, 5, i * 0.8f);
			curRes = 34;
			curK = 0.4f;
			tentacle (sinf (a) * 2, 4, -cosf (a) * 2, a, -0.75f, 13, 0.95f,
					i & 1 ? 0.18f : -0.18f, 0.2f, 0xa020b0, M_WET);
		}
		cur->glow[0] = 0.5f; cur->glow[1] = 0.1f; cur->glow[2] = 0.6f;
		cur->glow[3] = 8;
		return end (7);

	case 18: /* Penguin Cyclops */
		root (L3D_ANIM_SWING, 0, 0, 0, 0, 0, 1, 0.12f, 9, 0);
		curK = 1.4f;
		ell (0, 4.6f, 0.4f, 3.7f, 3.9f, 3.5f, 0x109818, M_WET);
		ell (0, 4.2f, -1.8f, 2.6f, 3, 1.7f, 0x70e070, M_SKIN);
		cap (0, 7, 0.4f, 0, 12, -0.8f, 1.3f, 1.0f, 0x109818, M_WET);
		ell (0, 13, -0.9f, 2.4f, 1.9f, 2.2f, 0x18b020, M_WET);
		curK = 0.3f;
		cap (0, 12.1f, -2.8f, 0, 11.7f, -4.8f, 0.8f, 0.12f, 0xf0c818, M_WET);
		eye (0, 13.7f, -2.2f, 1.45f, 0, 0, -1, 0xffffff, 0x101010);
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			apart (L3D_ANIM_SWING, s * 3.2f, 6.4f, 0, 0, 0, 1, 0.5f, 11,
					i * 3.14f);
			curRes = 24;
			ell (s * 4.0f, 5.0f, 0.2f, 0.8f, 2.5f, 1.5f, 0xf0d020, M_SKIN);
			apart (L3D_ANIM_WALK, s * 1.6f, 1.4f, 0, 1, 0, 0, 0.8f, 18,
					i * 3.14f);
			curRes = 22;
			ell (s * 1.8f, 0.5f, -1.4f, 1.3f, 0.5f, 2.3f, 0xf0c818, M_WET);
		}
		return end (5);

	case 19: /* Chicken */
		root (L3D_ANIM_HOP, 0, 0, 0, 0, 1, 0, 1.1f, 11, 0);
		curK = 0.9f;
		ell (0, 4.3f, 0.6f, 2.3f, 2.1f, 3, 0xf4f4ff, M_FUR);
		cap (0, 5, -1.6f, 0, 7.6f, -2.6f, 1.1f, 0.9f, 0xffffff, M_FUR);
		ball (0, 8.3f, -2.8f, 1.25f, 0xffffff, M_FUR);
		cap (0, 5, 3, 0, 7, 4.6f, 1.2f, 0.5f, 0xe0e0f8, M_FUR);
		curK = 0.2f;
		cap (0, 8.1f, -3.8f, 0, 7.9f, -5, 0.5f, 0.1f, 0xf0b010, M_WET);
		for (i = 0; i < 3; ++i)
			ball (0, 9.7f - i * 0.1f, -3.3f + i * 0.7f, 0.55f, 0xe01020,
					M_SKIN);
		ell (0, 7.1f, -3.8f, 0.4f, 0.7f, 0.4f, 0xe01020, M_SKIN);
		eye (-0.95f, 8.6f, -3.3f, 0.4f, -1, 0, -0.5f, 0xfff0a0, 0x101010);
		eye (0.95f, 8.6f, -3.3f, 0.4f, 1, 0, -0.5f, 0xfff0a0, 0x101010);
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			int j;
			apart (L3D_ANIM_SWING, s * 1.9f, 5, 0, 0, 0, 1, 0.8f, 16,
					i * 3.14f);
			curRes = 28;
			ell (s * 3.8f, 5.2f, 0.7f, 2.2f, 0.5f, 1.9f, 0xffffff, M_FUR);
			ell (s * 3.2f, 5.1f, 0.2f, 1.2f, 0.6f, 1, 0x7020c0, M_FUR);
			apart (L3D_ANIM_WALK, s, 2.8f, 0.4f, 1, 0, 0, 0.8f, 20,
					i * 3.14f);
			curRes = 28;
			curK = 0.2f;
			cap (s, 2.8f, 0.4f, s * 1.1f, 0.4f, 0.4f, 0.35f, 0.28f, 0xf0b010,
					M_SKIN);
			for (j = -1; j < 2; ++j)
				cap (s * 1.1f, 0.35f, 0.4f, s * 1.1f + j * 0.8f, 0.2f, -1.2f,
						0.28f, 0.12f, 0xf0b010, M_SKIN);
		}
		return end (4);

	case 20: /* Bubble Vine */
		curK = 0.6f;
		for (i = 0; i < 8; ++i)
		{
			float b = i * 0.9f, c = (i + 1) * 0.9f;
			cap (sinf (b) * 1.2f, i * 1.1f, cosf (b) * 1.2f, sinf (c) * 1.2f,
					(i + 1) * 1.1f, cosf (c) * 1.2f, 0.75f, 0.65f,
					i & 1 ? 0xc02020 : 0x18a020, M_WET);
		}
		for (i = 0; i < 4; ++i)
		{
			a = i * 1.5708f;
			apart (L3D_ANIM_SWING, 0, 8, 0, cosf (a), 0, sinf (a), 0.22f, 2.2f,
					i * 1.5f);
			curRes = 34;
			curK = 0.4f;
			cap (0, 8, 0, sinf (a) * 3.9f, 12.4f, cosf (a) * 3.9f, 0.5f, 0.35f,
					0x20c028, M_WET);
			ball (sinf (a) * 4.4f, 13.4f + (i & 1), cosf (a) * 4.4f, 2.7f,
					0x7080ff, M_GLASS);
			curOp = OP_PAINT;
			ball (sinf (a) * 4.4f - 1.3f, 15.4f + (i & 1),
					cosf (a) * 4.4f - 1.3f, 0.9f, 0xffffff, M_GLOW);
		}
		return end (5);

	case 21: /* Bug-Eyed Bait: worm with goggle eyes */
		for (i = 0; i < 6; ++i)
		{
			apart (L3D_ANIM_BOB, 0, 0, 0, 1, 0.3f, 0, 0.9f, 5, -i * 0.8f);
			curRes = 24;
			curK = 0.4f;
			ell (0, 1.9f - i * 0.12f, 0.5f + i * 2.1f, 1.9f - i * 0.2f,
					1.8f - i * 0.2f, 1.4f, i & 1 ? 0xff60ff : 0xb018c0,
					M_WET);
		}
		apart (L3D_ANIM_BOB, 0, 0, 0, 0, 1, 0, 0.5f, 5, 0);
		curK = 1;
		cap (0, 2, 0, 0, 5.4f, -1.4f, 1.8f, 1.7f, 0xc020d0, M_WET);
		ell (0, 6.6f, -1.8f, 2.9f, 2.1f, 2.3f, 0xd838e0, M_WET);
		curK = 0.2f;
		cap (-0.8f, 8.2f, -1.6f, -1.6f, 11, -2, 0.28f, 0.2f, 0xff80ff, M_WET);
		cap (0.8f, 8.2f, -1.6f, 1.6f, 11, -2, 0.28f, 0.2f, 0xff80ff, M_WET);
		ball (-1.6f, 11, -2, 0.5f, 0xffe0ff, M_GLOW);
		ball (1.6f, 11, -2, 0.5f, 0xffe0ff, M_GLOW);
		eye (-2.1f, 7.4f, -3, 2.0f, -0.25f, 0, -1, 0xffffff, 0x101010);
		eye (2.1f, 7.4f, -3, 2.0f, 0.25f, 0, -1, 0xffffff, 0x101010);
		return end (5);

	case 22: /* Goo Burger: rises out of its puddle to stare at you */
		curK = 1.2f;
		ell (0, 0.6f, 0, 7.6f, 1.2f, 7, 0x1818e0, M_WET);
		ell (0, 1.6f, 0, 6, 1.2f, 5.6f, 0xd828d8, M_WET);
		apart (L3D_ANIM_BOB, 0, 0, 0, 0, 1, 0, 2.6f, 1.6f, 0);
		curK = 1.2f;
		cap (0, -3, 0, 0, 7, 0, 1.9f, 1.4f, 0xff50ff, M_WET);
		ell (0, 8, 0, 4.6f, 1.7f, 2.6f, 0x2020f0, M_WET);
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			part ();
			setAnim (&curAnim, L3D_ANIM_BOB, 0, 0, 0, 0, 1, 0, 2.6f, 1.6f, 0);
			curRes = 26;
			ball (s * 2.4f, 9.6f, -0.8f, 1.8f, 0xffffff, M_WET);
			curOp = OP_PAINT;
			ball (s * 2.6f, 9.6f, -2.6f, 0.95f, 0x080830, M_WET);
		}
		return end (6);

	case 23: /* Evil One: a big brown lump in goggles */
		root (L3D_ANIM_SWING, 0, 0, 0, 0, 0, 1, 0.05f, 1.4f, 0);
		curRes = 56;
		curK = 2;
		ell (0, 6.5f, 0.5f, 6, 6.4f, 5.4f, 0x7a4408, M_FUR);
		ell (0, 5.4f, -3.4f, 4, 4.4f, 2.4f, 0xa86820, M_FUR);
		ell (0, 14.5f, -0.4f, 4, 3.4f, 3.6f, 0x8a5010, M_FUR);
		ell (0, 13.2f, -3.6f, 2, 1.4f, 1.6f, 0xc08040, M_FUR);
		curK = 0.8f;
		tentacle (3, 3, 4, 2.4f, 0.05f, 12, 1.3f, -0.25f, 0.1f, 0x6a3a06,
				M_FUR);
		ball (0, 9.8f, -4.6f, 0.9f, 0xe01010, M_GLOW);
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			part ();
			curRes = 32;
			curK = 0.25f;
			cyl (s * 2.1f, 15.6f, -3.6f, 2, 1.1f, 1.9f, 0.3f, 0x606870,
					M_METAL);
			ell (s * 2.1f, 15.6f, -4.6f, 1.45f, 1.45f, 0.5f, 0x050505,
					M_GLASS);
			ball (s * 2.1f - 0.4f, 16, -5, 0.35f, 0xff2010, M_GLOW);
			apart (L3D_ANIM_SWING, s * 5, 9, 0, 1, 0, 0, 0.25f, 1.4f,
					i * 3.14f);
			cap (s * 5, 9.4f, 0, s * 7, 5, -2.6f, 1.9f, 1.3f, 0x7a4408,
					M_FUR);
		}
		return end (8);

	case 24: /* Brainbox Bulldozer: a machine with a red cap */
		curK = 0.25f;
		box (0, 3.6f, 0, 3.6f, 1.6f, 4.6f, 0.4f, 0x4a5058, M_METAL);
		box (0, 5.8f, 1, 2.6f, 1.2f, 2.8f, 0.4f, 0x586470, M_METAL);
		cap (0, 6, 0.8f, 0, 9.4f, 0.8f, 0.7f, 0.6f, 0x909aa4, M_METAL);
		box (0, 2.8f, -6.4f, 5.4f, 2.4f, 0.55f, 0.3f, 0x1070a0, M_METAL);
		cap (-3, 3, -4, -3, 2.8f, -6.2f, 0.5f, 0.5f, 0x707880, M_METAL);
		cap (3, 3, -4, 3, 2.8f, -6.2f, 0.5f, 0.5f, 0x707880, M_METAL);
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			int j;
			box (s * 4.3f, 1.8f, 0, 1.2f, 1.8f, 5.4f, 1.1f, 0x202428,
					M_METAL);
			for (j = 0; j < 7; ++j)
				box (s * 4.3f, 3.55f, -4.4f + j * 1.45f, 1.35f, 0.28f, 0.35f,
						0.1f, 0x808890, M_METAL);
		}
		apart (L3D_ANIM_PULSE, 0, 9, 0.8f, 0, 1, 0, 0.05f, 4, 0);
		curK = 0.4f;
		ell (0, 9.8f, 0.8f, 3.2f, 1.9f, 3.2f, 0xe02018, M_WET);
		ell (0, 9.2f, 0.8f, 3.5f, 0.6f, 3.5f, 0xffa090, M_GLOW);
		return end (6);

	case 25: /* Zex's Beauty: horns, wings, and far too many teeth */
	default:
		root (L3D_ANIM_HOP, 0, 0, 0, 0, 1, 0, 2.4f, 6, 0);
		curRes = 60;
		curK = 1.8f;
		ell (0, 8, 1, 5, 6, 4.4f, 0x0a5a10, M_SKIN);
		ell (0, 16, -0.6f, 5.4f, 4.6f, 4.6f, 0x0e7a18, M_SKIN);
		ell (0, 12.6f, -3.6f, 3.4f, 3, 2.6f, 0x149020, M_SKIN);
		cap (-3.6f, 18.4f, -3.4f, -0.6f, 16.8f, -4.8f, 0.9f, 0.7f, 0x0a5a10,
				M_SKIN);
		cap (3.6f, 18.4f, -3.4f, 0.6f, 16.8f, -4.8f, 0.9f, 0.7f, 0x0a5a10,
				M_SKIN);
		curOp = OP_CUT;
		curK = 0.4f;
		ell (0, 12, -5.8f, 2.7f, 2.8f, 2.8f, 0x600404, M_WET);
		curOp = OP_ADD;
		curK = 0.15f;
		for (i = 0; i < 4; ++i)
		{
			float tx = -1.9f + i * 1.27f;
			cap (tx, 14.6f, -5.6f, tx, 12.6f, -5.9f, 0.5f, 0.06f, 0xffffe8,
					M_WET);
			cap (tx, 9.6f, -5.5f, tx, 11.3f, -5.8f, 0.45f, 0.06f, 0xffffe8,
					M_WET);
		}
		for (i = 0; i < 2; ++i)
		{
			float s = i ? 1 : -1;
			int j;
			part ();
			curRes = 22;
			ell (s * 2.4f, 17, -4.3f, 1.35f, 0.85f, 0.8f, 0xff2010, M_GLOW);
			curOp = OP_PAINT;
			ell (s * 2.4f, 17, -5.1f, 0.25f, 0.9f, 0.6f, 0x100000, M_WET);
			part ();
			curK = 0.4f;
			cap (s * 3, 19, 0, s * 7, 21.5f, 0, 1.3f, 1, 0xb07818, M_STONE);
			cap (s * 7, 21.5f, 0, s * 7.6f, 26, -1.4f, 1, 0.15f, 0xd8a838,
					M_STONE);
			cap (s * 5, 20.6f, 0, s * 4.4f, 23.6f, -0.6f, 0.7f, 0.12f,
					0xd8a838, M_STONE);
			apart (L3D_ANIM_SWING, s * 4, 11, 2, 0, 0, 1, 0.45f, 6,
					i * 3.14f);
			curK = 0.5f;
			cap (s * 4, 11, 2, s * 13, 14, 3, 1, 0.4f, 0x084a0c, M_SKIN);
			for (j = 0; j < 3; ++j)
				cap (s * (6 + j * 3), 11.8f + j * 0.9f, 2.6f, s * (6.5f + j * 3),
						6.5f + j * 1.6f, 3.6f, 0.85f, 0.15f, 0x0a5a10, M_SKIN);
			apart (L3D_ANIM_WALK, s * 2.6f, 4, 0.6f, 1, 0, 0, 0.8f, 14,
					i * 3.14f);
			curK = 0.6f;
			cap (s * 2.6f, 5, 0.8f, s * 3.4f, 1.2f, 0, 1.9f, 1.1f, 0x0a5a10,
					M_SKIN);
			for (j = -1; j < 2; ++j)
				cap (s * 3.4f + j, 0.8f, -0.6f, s * 3.4f + j * 1.6f, 0.4f,
						-3.2f, 0.7f, 0.1f, 0xd8c040, M_WET);
		}
		cur->glow[0] = 0.8f; cur->glow[1] = 0.08f; cur->glow[2] = 0.02f;
		cur->glow[3] = 17;
		return end (9);
	}
}

/* ----------------------------- Energy nodes ---------------------------- */

L3D_Model *
L3D_BuildEnergy (int type)
{
	int i, j;
	float a;

	begin ();
	curRes = 72;
#define GLOW(r,g,b,h) (cur->glow[0] = r, cur->glow[1] = g, \
		cur->glow[2] = b, cur->glow[3] = h)
	switch (type)
	{
	case L3D_EN_AQUAHELIX: /* open steel silo full of blue light */
		curK = 0.4f;
		cyl (0, 14, 0, 1, 14, 14, 1.2f, 0x80868c, M_METAL);
		tor (0, 27, 0, 1, 13.4f, 1.4f, 0xa8b0b8, M_METAL);
		tor (0, 9, 0, 1, 13.9f, 0.6f, 0x50565c, M_METAL);
		curOp = OP_CUT;
		cyl (0, 20, 0, 1, 18, 11.8f, 0.5f, 0x085078, M_METAL);
		box (0, 9, -13, 4.6f, 9, 6, 3.4f, 0x10607a, M_METAL);
		part ();
		curRes = 60;
		curK = 0.5f;
		for (i = 0; i < 24; ++i)
		{
			a = i * 0.42f;
			cap (cosf (a) * 5, 2 + i * 1.05f, sinf (a) * 5,
					cosf (a + 0.42f) * 5, 3.05f + i * 1.05f,
					sinf (a + 0.42f) * 5, 1, 1, 0x40f0ff, M_GLOW);
			cap (-cosf (a) * 5, 2 + i * 1.05f, -sinf (a) * 5,
					-cosf (a + 0.42f) * 5, 3.05f + i * 1.05f,
					-sinf (a + 0.42f) * 5, 1, 1, 0x2090ff, M_GLOW);
		}
		setAnim (&curAnim, L3D_ANIM_SPIN, 0, 0, 0, 0, 1, 0, 1, 0.8f, 0);
		part ();
		for (i = 0; i < 2; ++i)
			ball ((i * 2 - 1) * 7.2f, 7, -13, 1, 0xff2010, M_GLOW);
		GLOW (0.2f, 1.4f, 1.8f, 12);
		return end (15);

	case L3D_EN_BURVIXCASTER: /* red shell with purple antennas */
		curK = 1.5f;
		ell (0, 6, 0, 11, 9.5f, 10, 0xb01018, M_WET);
		ell (0, 1, 0, 14, 2.4f, 13, 0x8a0a10, M_WET);
		for (i = 0; i < 6; ++i)
			tor (0, 6, 0, 0, 9.5f - i * 0.2f, 1.1f, 0xd82028, M_WET);
		curK = 0.8f;
		tor (0, 8, 2, 0, 11, 1.8f, 0xa0b0ff, M_METAL);
		for (i = 0; i < 4; ++i)
		{
			static const float at[4][3] = {{3, 24, 0}, {-12, 13, -3},
					{11, 12, -4}, {8, 17, 7}};
			part ();
			curK = 0.3f;
			cap (at[i][0] * 0.8f, 2, at[i][2], at[i][0], at[i][1], at[i][2],
					0.9f, 0.6f, 0x9018a0, M_METAL);
			apart (L3D_ANIM_PULSE, at[i][0], at[i][1], at[i][2], 0, 1, 0,
					0.25f, 4, i);
			curRes = 26;
			ell (at[i][0], at[i][1] + 1, at[i][2], 2.8f, 1.6f, 2.8f, 0xf0f0ff,
					M_GLOW);
		}
		GLOW (1.0f, 0.5f, 1.2f, 22);
		return end (13);

	case L3D_EN_EGGCASE: /* Mycon egg shards in a hot crater */
		curK = 2;
		ell (0, 0, 0, 20, 4.4f, 15, 0x301810, M_STONE);
		tor (0, 2.4f, 0, 1, 12, 2.6f, 0x2a1410, M_STONE);
		curOp = OP_CUT;
		ell (0, 5.2f, 0, 11.6f, 3.4f, 9.4f, 0xff3808, M_GLOW);
		part ();
		curK = 0.8f;
		for (i = 0; i < 6; ++i)
		{
			a = i * 1.0472f;
			ell (cosf (a) * 5, 3.4f + (i % 3), sinf (a) * 4, 2.6f, 3.4f, 2.4f,
					0x606468, M_STONE);
		}
		curOp = OP_CUT;
		for (i = 0; i < 6; ++i)
		{
			a = i * 1.0472f;
			ball (cosf (a) * 4, 7 + (i % 3), sinf (a) * 3, 2.1f, 0xff6010,
					M_GLOW);
		}
		GLOW (2.0f, 0.5f, 0.1f, 5);
		return end (17);

	case L3D_EN_FWIFFO: /* the Spathi Eluder */
		root (L3D_ANIM_BOB, 0, 0, 0, 0, 1, 0, 0.7f, 1.2f, 0);
		curK = 0.5f;
		ball (0, 12, 0, 5.4f, 0xc01018, M_METAL);
		curOp = OP_PAINT;
		ell (0, 13.4f, -5, 2.4f, 1.3f, 2, 0xffe080, M_GLOW);
		{
			static const float p[6][4] = {{0, 23, 0, 3}, {16, 12, 0, 2.3f},
					{-16, 13, 0, 1.9f}, {2, 2.6f, 3, 2}, {-8, 5, -8, 2},
					{5, 12, 14, 2.2f}};
			static const unsigned c[6] = {0x10c020, 0x2030e0, 0xd0a010,
					0xe020e0, 0xb01818, 0x20c0c0};
			part ();
			curK = 0.3f;
			for (i = 0; i < 6; ++i)
			{
				cap (0, 12, 0, p[i][0], p[i][1], p[i][2], 0.75f, 0.6f,
						0xb0b4b8, M_METAL);
				ball (p[i][0], p[i][1], p[i][2], p[i][3], c[i], M_METAL);
			}
		}
		GLOW (0.7f, 0.5f, 0.2f, 13);
		return end (12);

	case L3D_EN_MAIDENS: /* Shofixti hibernation capsules */
		curK = 0.4f;
		cyl (0, 1.4f, 0, 1, 1.4f, 9.4f, 0.6f, 0x7a4410, M_METAL);
		cyl (0, 14.6f, 0, 1, 0.8f, 8, 0.5f, 0x505860, M_METAL);
		for (i = 0; i < 6; ++i)
		{
			a = i * 1.0472f;
			part ();
			curK = 0.3f;
			cap (sinf (a) * 6, 4.6f, cosf (a) * 6, sinf (a) * 6, 12.6f,
					cosf (a) * 6, 2.5f, 2.5f, 0x90b0ff, M_GLASS);
			curOp = OP_PAINT;
			ell (sinf (a) * 8, 8, cosf (a) * 8, 1.2f, 3, 1.2f, 0x40d0c0,
					M_GLOW);
		}
		apart (L3D_ANIM_PULSE, 0, 16, 0, 0, 1, 0, 0.2f, 4, 0);
		ball (0, 16.4f, 0, 1.3f, 0x30ff50, M_GLOW);
		GLOW (0.4f, 0.8f, 1.3f, 10);
		return end (10);

	case L3D_EN_MOONBASE:
		curRes = 84;
		curK = 0.3f;
		box (0, 6, 0, 20, 6, 13, 0.5f, 0x70767c, M_METAL);
		box (0, 12.4f, 0, 20.8f, 0.7f, 13.8f, 0.3f, 0x9aa0a6, M_METAL);
		box (-9, 13.2f, 0, 7, 0.5f, 7.5f, 0.2f, 0x0c7a18, M_GLASS);
		box (10, 15, 6, 4.4f, 2.4f, 4.4f, 0.4f, 0x60666c, M_METAL);
		for (i = 0; i < 9; ++i)
			box (-16.5f + i * 4.1f, 6, -13, 0.5f, 5.4f, 0.6f, 0.2f, 0x50565c,
					M_METAL);
		curOp = OP_PAINT;
		for (i = 0; i < 3; ++i)
		{
			box (-9, 4 + i * 2.6f, -13.2f, 8, 0.5f, 0.9f, 0, i & 1 ? 0x2070a0
					: 0xd01818, M_GLOW);
			box (20.4f, 5 + i * 2.2f, -4, 1, 0.5f, 6, 0, 0xd01818, M_GLOW);
		}
		curOp = OP_CUT;
		box (8, 3.6f, -13.4f, 4, 3.6f, 1.2f, 0.2f, 0x202428, M_METAL);
		part ();
		cap (10, 14, 0, 10, 28, 0, 0.6f, 0.3f, 0x90b0d0, M_METAL);
		apart (L3D_ANIM_PULSE, 10, 28, 0, 0, 1, 0, 0.35f, 4, 0);
		curRes = 40;
		ball (10, 28, 0, 1.4f, 0x60ff70, M_GLOW);
		tor (10, 28, 0, 1, 5, 0.3f, 0x20ff40, M_GLOW);
		tor (10, 28, 0, 2, 5, 0.3f, 0x20ff40, M_GLOW);
		GLOW (0.3f, 1.6f, 0.4f, 28);
		return end (20);

	case L3D_EN_SUNDEVICE:
		curK = 0.5f;
		for (i = 0; i < 4; ++i)
		{
			a = i * 1.5708f + 0.78f;
			cap (0, 2, 0, sinf (a) * 6, 0.5f, cosf (a) * 6, 1, 0.8f, 0xb08818,
					M_METAL);
		}
		ball (0, 4, 0, 2.8f, 0xb018c8, M_GLOW);
		cap (0, 6, 0, 0, 17, 0, 1.2f, 1.2f, 0xb01414, M_METAL);
		for (i = 0; i < 8; ++i)
		{
			a = i * 0.7854f;
			cap (0, 16, 0, sinf (a) * 6.4f, 19, cosf (a) * 6.4f, 0.7f, 0.5f,
					0xc82010, M_METAL);
			cap (sinf (a) * 6.4f, 19, cosf (a) * 6.4f, sinf (a) * 8.6f, 14.5f,
					cosf (a) * 8.6f, 0.5f, 0.15f, 0xf08010, M_METAL);
		}
		apart (L3D_ANIM_PULSE, 0, 19.5f, 0, 0, 1, 0, 0.18f, 3, 0);
		ball (0, 19.5f, 0, 3, 0xffd030, M_GLOW);
		GLOW (2.4f, 1.6f, 0.4f, 20);
		return end (7);

	case L3D_EN_SYREENVAULT: /* round vault door set in a rock face */
		curK = 2;
		ell (0, 6, 9, 22, 19, 12, 0x484440, M_STONE);
		ell (-14, 2, 6, 9, 9, 9, 0x403c38, M_STONE);
		ell (14, 2, 7, 10, 8, 9, 0x403c38, M_STONE);
		part ();
		curRes = 64;
		curK = 0.4f;
		cyl (0, 14, -2.6f, 2, 2.6f, 14, 0.9f, 0x8a9096, M_METAL);
		tor (0, 14, -4.8f, 2, 14, 1.1f, 0xa01010, M_METAL);
		box (0, 14, -5.2f, 13.4f, 0.55f, 0.5f, 0.2f, 0x585e64, M_METAL);
		box (0, 14, -5.2f, 0.55f, 13.4f, 0.5f, 0.2f, 0x585e64, M_METAL);
		box (0, 7.5f, -5.6f, 4.2f, 3, 1.2f, 0.3f, 0xb0b6bc, M_METAL);
		for (i = 0; i < 8; ++i)
		{
			a = i * 0.7854f + 0.39f;
			ball (sinf (a) * 14, 14 + cosf (a) * 14, -4.6f, 1.8f, 0xd01818,
					M_GLOW);
		}
		curOp = OP_PAINT;
		ball (0.6f, 7, -7, 1.4f, 0xffb010, M_GLOW);
		ball (-2.4f, 8.2f, -7, 0.8f, 0x30ff40, M_GLOW);
		ball (2.6f, 8.6f, -7, 0.8f, 0x4060ff, M_GLOW);
		GLOW (1.2f, 0.3f, 0.2f, 12);
		return end (19);

	case L3D_EN_TAALODEVICE: /* rock creature shield, outlined in red */
		curK = 2;
		ell (-6, 7, 0, 7, 9, 6.4f, 0x74706c, M_STONE);
		cap (-6, 10, 0, -5, 20, 0, 6, 3.4f, 0x807c78, M_STONE);
		ell (8, 5, 0, 9, 9, 6.6f, 0x6c6864, M_STONE);
		ell (0, 0, 0, 17, 3, 9, 0x5c5854, M_STONE);
		curOp = OP_CUT;
		ell (7.6f, 8.6f, -6.4f, 3, 2.4f, 2, 0x900808, M_GLOW);
		apart (L3D_ANIM_PULSE, 7.6f, 8.6f, -5, 0, 0, 1, 0.12f, 4, 0);
		curRes = 40;
		tor (7.6f, 8.6f, -5.2f, 2, 3.4f, 0.55f, 0xff3030, M_GLOW);
		GLOW (1.6f, 0.2f, 0.15f, 10);
		return end (15);

	case L3D_EN_UMGAHCASTER:
		curK = 3;
		ell (0, 9, 0, 9.4f, 14, 8.6f, 0x1818d8, M_WET);
		for (i = 0; i < 5; ++i)
		{
			a = i * 1.2566f + 0.63f;
			ell (sinf (a) * 10, 2.6f, -cosf (a) * 9, 5.6f, 4.4f, 5.4f,
					0x1010b0, M_WET);
		}
		curK = 0.4f;
		for (i = 0; i < 3; ++i)
			cap (-7 + i * 7, 10, 3, -7.5f + i * 7.5f, 26 - i * 2, 4, 1.1f,
					0.9f, 0x3080a0, M_METAL);
		box (0, 6, -9.4f, 4.6f, 3.4f, 1.2f, 0.5f, 0xb8c0b8, M_METAL);
		curOp = OP_PAINT;
		for (i = 0; i < 4; ++i)
			for (j = 0; j < 3; ++j)
				if ((i * 7 + j * 5) % 3)
					box (-3.2f + i * 2.1f, 4 + j * 1.9f, -10.6f, 0.7f, 0.6f,
							0.6f, 0, 0x20ff30, M_GLOW);
		GLOW (0.3f, 1.0f, 1.2f, 8);
		return end (13);

	case L3D_EN_URQUANWRECK: /* crumpled Dreadnought scout */
		curK = 1;
		cap (-8, 4, 3, 8, 11, -2, 3.4f, 2, 0x10a020, M_METAL);
		ell (8, 11.6f, -2.4f, 4.4f, 3, 3, 0x18c028, M_METAL);
		cap (-2, 6, 1, -6, 12, 8, 1.6f, 0.4f, 0x0c7818, M_METAL);
		cap (0, 7, 0, 4, 3, -9, 1.6f, 0.5f, 0x0c7818, M_METAL);
		for (i = 0; i < 8; ++i)
		{
			a = i * 0.9f + 0.4f;
			ell (sinf (a) * (9 + i % 3 * 2), 0.6f, cosf (a) * (7 + i % 4),
					1.6f + i % 2, 1.1f, 1.3f, i & 1 ? 0x0e8a1c : 0x5a3a10,
					M_METAL);
		}
		ell (0, 0, 0, 14, 1.4f, 10, 0x3a2410, M_STONE);
		part ();
		ball (10.6f, 13, -3.6f, 1.6f, 0x90d0ff, M_GLOW);
		GLOW (1.3f, 0.6f, 0.2f, 8);
		return end (12);

	case L3D_EN_UTWIGBOMB: /* steel column in cracked hot rock */
		curK = 1.6f;
		ell (0, 0, 0, 19, 8, 17, 0x2c1410, M_STONE);
		for (i = 0; i < 9; ++i)
		{
			a = i * 0.698f;
			ell (sinf (a) * 13, 2.4f, cosf (a) * 12, 4.6f, 3.6f + i % 3, 4.4f,
					i % 3 ? 0x341a14 : 0x6a1408, M_STONE);
		}
		part ();
		curK = 0.4f;
		cyl (0, 16, 0, 1, 16, 7.4f, 2.4f, 0x8c9298, M_METAL);
		for (i = 0; i < 3; ++i)
			tor (0, 13 + i * 4.5f, 0, 1, 7.3f, 0.6f, 0xe02018, M_GLOW);
		tor (0, 7.6f, 0, 1, 8.6f, 1.2f, 0xff5010, M_GLOW);
		GLOW (2.2f, 0.5f, 0.15f, 9);
		return end (17);

	case L3D_EN_RUINS:
	default: /* collapsed towers under an energy arc */
		curRes = 90;
		curK = 0.3f;
		for (i = 0; i < 13; ++i)
		{
			static const float t[13][4] = {
				{0, 0, 17, 3.4f}, {7, 3, 26, 3.6f}, {-7, 2, 14, 3.2f},
				{12, -4, 11, 2.8f}, {-13, -3, 9, 2.6f}, {3, -8, 7, 3},
				{-4, -9, 10, 2.4f}, {-3, 9, 21, 2.8f}, {10, 10, 13, 3},
				{-12, 8, 11, 2.8f}, {16, 3, 6, 2.4f}, {-17, 2, 5, 2.2f},
				{-9, -12, 4, 2.4f}};
			static const unsigned c[3] = {0x70767c, 0x2070a0, 0x565450};
			float h = t[i][2], r = t[i][3];
			if (i % 3 == 1)
				cyl (t[i][0], h * 0.5f, t[i][1], 1, h * 0.5f, r, 0.6f,
						c[i % 3], M_METAL);
			else
				box (t[i][0], h * 0.5f, t[i][1], r, h * 0.5f, r * 0.9f, 0.4f,
						c[i % 3], M_STONE);
			for (j = 0; j < 3; ++j)
				box (t[i][0], h * (0.3f + 0.2f * j), t[i][1], r + 0.35f, 0.35f,
						r + 0.2f, 0.1f, 0x30343a, M_METAL);
		}
		curOp = OP_CUT;
		curK = 0.8f;
		ball (2, 19, -4, 4, 0x2a2622, M_STONE);
		ball (10, 27, 1, 4.4f, 0x2a2622, M_STONE);
		ball (-8, 15, -2, 3, 0x2a2622, M_STONE);
		ball (-1, 22, 7, 3, 0x2a2622, M_STONE);
		part ();
		curK = 2;
		ell (0, 0, 0, 20, 2, 16, 0x4a4540, M_STONE);
		for (i = 0; i < 14; ++i)
			ell (sinf (i * 2.4f) * (5 + i), 1.2f, cosf (i * 2.4f) * (4 + i * 0.8f),
					2, 1.3f, 1.8f, 0x565048, M_STONE);
		apart (L3D_ANIM_PULSE, 0, 0, 0, 0, 1, 0, 0.04f, 5, 0);
		curK = 0.4f;
		{
			float px = -21, py = 1, pz = 0;
			for (i = 1; i <= 14; ++i)
			{
				float b = 3.14159f * i / 14;
				float r = 1 + 0.12f * sinf (i * 2.7f);
				float qx = -cosf (b) * 21 * r, qy = 1 + sinf (b) * 32 * r;
				float qz = sinf (i * 1.9f) * 2;
				cap (px, py, pz, qx, qy, qz, 0.45f, 0.45f, 0xff4a18, M_GLOW);
				px = qx; py = qy; pz = qz;
			}
		}
		GLOW (1.8f, 0.5f, 0.15f, 14);
		return end (20);
	}
#undef GLOW
}

L3D_Model *
L3D_BuildCanister (void)
{
	begin ();
	root (L3D_ANIM_SPIN, 0, 0, 0, 0, 1, 0, 1, 0.8f, 0);
	curK = 0.3f;
	cyl (0, 4.4f, 0, 1, 3.6f, 3, 1, 0xa4aab0, M_METAL);
	cyl (0, 4.4f, 0, 1, 0.75f, 3.15f, 0.2f, 0x30ff50, M_GLOW);
	cyl (0, 8.2f, 0, 1, 0.5f, 1.6f, 0.2f, 0x60666c, M_METAL);
	cyl (0, 0.6f, 0, 1, 0.6f, 3.4f, 0.3f, 0x60666c, M_METAL);
	cur->glow[0] = 0.2f; cur->glow[1] = 1.0f; cur->glow[2] = 0.3f;
	cur->glow[3] = 4;
	return end (3.4f);
}

/* ---------------------------- Hard-edged meshes ------------------------ */

typedef struct
{
	L3D_Vertex *v;
	unsigned *ix;
	int nv, cap;
} Soup;

static void
tri (Soup *s, V3 a, V3 b, V3 c, unsigned col, const unsigned char *mat,
		float bright)
{
	V3 n = norm3 (cross3 (sub3 (b, a), sub3 (c, a)));
	V3 p[3];
	int i, j;
	p[0] = a; p[1] = b; p[2] = c;
	if (s->nv + 3 > s->cap)
	{
		s->cap = s->cap ? s->cap * 2 : 384;
		s->v = realloc (s->v, sizeof (*s->v) * s->cap);
		s->ix = realloc (s->ix, sizeof (*s->ix) * s->cap);
	}
	for (i = 0; i < 3; ++i)
	{
		L3D_Vertex *o = &s->v[s->nv];
		o->pos[0] = p[i].x; o->pos[1] = p[i].y; o->pos[2] = p[i].z;
		o->nrm[0] = n.x; o->nrm[1] = n.y; o->nrm[2] = n.z;
		o->col[0] = (unsigned char) clampf (((col >> 16) & 255) * bright, 0, 255);
		o->col[1] = (unsigned char) clampf (((col >> 8) & 255) * bright, 0, 255);
		o->col[2] = (unsigned char) clampf ((col & 255) * bright, 0, 255);
		o->col[3] = 255;
		for (j = 0; j < 4; ++j)
			o->mat[j] = mat[j];
		s->ix[s->nv] = s->nv;
		++s->nv;
	}
}

static unsigned rnd;
static float
frnd (void)
{
	rnd = rnd * 1664525u + 1013904223u;
	return (float) ((rnd >> 8) & 0xffff) / 65536.0f;
}

/* pointed prism from base towards dir */
static void
crystal (Soup *s, V3 base, V3 dir, float len, float r, int sides,
		unsigned col, const unsigned char *mat)
{
	V3 d = norm3 (dir), u, w, tip;
	V3 lo[8], mid[8];
	int i;

	u = norm3 (cross3 (d, fabsf (d.y) < 0.9f ? v3 (0, 1, 0) : v3 (1, 0, 0)));
	w = cross3 (d, u);
	for (i = 0; i < sides; ++i)
	{
		float a = i * 6.2831853f / sides;
		V3 o = add3 (mul3 (u, cosf (a) * r), mul3 (w, sinf (a) * r));
		lo[i] = add3 (base, mul3 (o, 0.8f));
		mid[i] = add3 (add3 (base, o), mul3 (d, len * (0.68f + 0.1f * frnd ())));
	}
	tip = add3 (base, mul3 (d, len));
	for (i = 0; i < sides; ++i)
	{
		int j = (i + 1) % sides;
		tri (s, lo[i], mid[j], lo[j], col, mat, 0.75f);
		tri (s, lo[i], mid[i], mid[j], col, mat, 0.95f);
		tri (s, mid[i], tip, mid[j], col, mat, 1.2f);
	}
	/* fix winding if the frame is left-handed */
	{
		int k, first = s->nv - sides * 9;
		V3 c = add3 (base, mul3 (d, len * 0.4f));
		for (k = first; k < s->nv; k += 3)
		{
			L3D_Vertex *v = &s->v[k];
			V3 p = v3 (v->pos[0], v->pos[1], v->pos[2]);
			V3 n = v3 (v->nrm[0], v->nrm[1], v->nrm[2]);
			if (dot3 (sub3 (p, c), n) < 0)
			{
				int m, q;
				L3D_Vertex t = v[1];
				v[1] = v[2];
				v[2] = t;
				for (m = 0; m < 3; ++m)
					for (q = 0; q < 3; ++q)
						v[m].nrm[q] = -v[m].nrm[q];
			}
		}
	}
}

/* lumpy rock; flat shaded */
static void
rock (Soup *s, V3 c, float r, float squash, unsigned col,
		const unsigned char *mat, int detail, float rough)
{
	int la, lo, rings = detail, segs = detail * 2;
	float *h = malloc (sizeof (float) * (rings + 1) * segs);
	V3 bump[7];
	int i;

	for (i = 0; i < 7; ++i)
		bump[i] = norm3 (v3 (frnd () - 0.5f, frnd () - 0.5f, frnd () - 0.5f));
	for (la = 0; la <= rings; ++la)
		for (lo = 0; lo < segs; ++lo)
		{
			float t = la * 3.14159265f / rings, p = lo * 6.2831853f / segs;
			V3 d = v3 (sinf (t) * cosf (p), cosf (t), sinf (t) * sinf (p));
			float k = 1 + ((la == 0 || la == rings) ? 0
					: (frnd () - 0.5f) * rough * 0.5f);
			for (i = 0; i < 7; ++i)
			{	/* chop off facets */
				float q = dot3 (d, bump[i]), lim = 0.62f + 0.05f * i;
				if (q > 0 && k * q > lim)
					k = lim / q;
			}
			h[la * segs + lo] = k * r;
		}
#define RP(a,o) add3 (c, v3 ( \
		sinf ((a) * 3.14159265f / rings) * cosf ((o) * 6.2831853f / segs) * h[(a) * segs + (o) % segs], \
		cosf ((a) * 3.14159265f / rings) * h[(a) * segs + ((a) == 0 || (a) == rings ? 0 : (o) % segs)] * squash, \
		sinf ((a) * 3.14159265f / rings) * sinf ((o) * 6.2831853f / segs) * h[(a) * segs + (o) % segs]))
	for (la = 0; la < rings; ++la)
		for (lo = 0; lo < segs; ++lo)
		{
			V3 a = RP (la, lo), b = RP (la, lo + 1);
			V3 e = RP (la + 1, lo), f = RP (la + 1, lo + 1);
			float br = 0.85f + 0.3f * frnd ();
			if (la > 0)
				tri (s, a, b, f, col, mat, br);
			if (la < rings - 1)
				tri (s, a, f, e, col, mat, br);
		}
#undef RP
	free (h);
}

L3D_Model *
L3D_BuildMineral (int cat, int size)
{
	static const unsigned colors[8] = {
		0x30c0d8, /* common */
		0xe02828, /* corrosive */
		0xa8acb4, /* base metals */
		0x3050ff, /* noble */
		0x28d040, /* rare earth */
		0xffc820, /* precious */
		0xff7a10, /* radioactive */
		0xc030f0  /* exotic */
	};
	static const unsigned char crysMat[4] = {235, 60, 70, 0};
	static const unsigned char hotMat[4] = {120, 0, 190, 0};
	static const unsigned char metalMat[4] = {200, 235, 6, 30};
	static const unsigned char rockMat[4] = {30, 0, 0, 200};
	Soup s;
	float scale = 0.75f + 0.45f * size;
	int n = 5 + size * 4, i;
	unsigned col = colors[cat & 7];
	V3 zero = {0, 0, 0};

	memset (&s, 0, sizeof (s));
	begin ();
	rnd = cat * 7919u + size * 104729u + 17u;

	rock (&s, zero, 3.4f * scale, 0.4f, 0x504a46, rockMat, 6, 0.5f);
	for (i = 0; i < n; ++i)
	{
		float a = i * 2.39996f, t = (float) i / n;
		V3 b = v3 (cosf (a) * t * 2.6f * scale, 0.2f, sinf (a) * t * 2.6f * scale);
		V3 d = v3 (cosf (a) * t * 0.9f, 1, sinf (a) * t * 0.9f);
		float len = (6.8f - 4.2f * t) * scale * (0.8f + 0.4f * frnd ());

		if (cat == 2 || cat == 5)
		{	/* metals: nuggets */
			b.y = (1.7f - t) * scale;
			rock (&s, b, (2.3f - 1.1f * t) * scale, 0.85f, col, metalMat, 6,
					0.35f);
		}
		else if (cat == 6)
			crystal (&s, b, d, len * 0.75f, 1.0f * scale, 4, col, hotMat);
		else
			crystal (&s, b, d, len, (1.05f - 0.35f * t) * scale,
					cat == 7 ? 3 : 6, col, crysMat);
	}
	addPart (s.v, s.nv, s.ix, s.nv);
	cur->glow[0] = ((col >> 16) & 255) / 255.0f * (cat == 6 ? 1.2f : 0.55f);
	cur->glow[1] = ((col >> 8) & 255) / 255.0f * (cat == 6 ? 1.2f : 0.55f);
	cur->glow[2] = (col & 255) / 255.0f * (cat == 6 ? 1.2f : 0.55f);
	cur->glow[3] = 5 * scale;
	return end (3.6f * scale);
}

L3D_Model *
L3D_BuildRock (int variant)
{
	static const unsigned char mat[4] = {25, 0, 0, 230};
	Soup s;
	V3 zero = {0, 0.1f, 0};
	memset (&s, 0, sizeof (s));
	begin ();
	rnd = variant * 31337u + 5u;
	rock (&s, zero, 1, 0.62f + 0.16f * (variant % 3), 0xffffff, mat, 8,
			0.22f);
	addPart (s.v, s.nv, s.ix, s.nv);
	return end (1);
}

void
L3D_FreeModel (L3D_Model *m)
{
	int i;
	if (!m)
		return;
	for (i = 0; i < m->num_parts; ++i)
	{
		free (m->parts[i].verts);
		free (m->parts[i].indices);
	}
	free (m);
}
