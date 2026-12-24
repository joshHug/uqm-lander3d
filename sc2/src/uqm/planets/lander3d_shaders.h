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

/* GLSL for the 3D planet lander view. Included by lander3d.c only.
 *
 * "Flat" space is the unrolled planet surface around the camera: x and z are
 * offsets on the surface map, y is height. bend() wraps it around a sphere
 * of curvature K: the real planet when in orbit, nearly flat on the ground.
 */

#define SL(...) #__VA_ARGS__ "\n"

static const char glslHeader[] = "#version 410 core\n";

static const char glslFrame[] = SL(
layout(std140) uniform Frame
{
	mat4 uVP;
	mat4 uInvVP;     /* rotation and projection only */
	mat4 uShadowVP;
	vec4 uCam;       /* map x, map y, height, time */
	vec4 uWorld;     /* map width, map height, K, sea level */
	vec4 uSun;       /* direction, intensity */
	vec4 uSunCol;    /* rgb, star visibility */
	vec4 uZenith;    /* rgb, air density */
	vec4 uHorizon;   /* rgb, fog density */
	vec4 uAmb;       /* rgb, altitude above ground */
	vec4 uLiq;       /* liquid type, heat, cloud cover, cloud altitude */
	vec4 uMisc;      /* frost, cracks, lightning flash, spare */
	vec4 uQuake[4];  /* map offset x, y, radius, strength */
	vec4 uLightPos[8]; /* flat offset, range */
	vec4 uLightCol[8];
};
const float PI = 3.14159265;

/* mountains would look absurd on a ball this small: flatten from orbit */
float relief() { return mix(1.0, 0.16, smoothstep(0.0009, 0.0062, uWorld.z)); }
vec3 bend(vec3 p)
{
	float R = 1.0 / uWorld.z;
	p.y *= relief();
	float a = clamp(p.x * uWorld.z, -PI, PI);
	float b = clamp(p.z * uWorld.z, -PI * 0.5, PI * 0.5);
	float r = R + p.y;
	/* R + y - 2 r sin^2 keeps precision when nearly flat */
	float sa = sin(a * 0.5); float sb = sin(b * 0.5);
	float cc = 1.0 - 2.0 * sa * sa; cc *= 1.0 - 2.0 * sb * sb;
	float drop = 2.0 * sa * sa + 2.0 * sb * sb - 4.0 * sa * sa * sb * sb;
	return vec3(r * cos(b) * sin(a), p.y - r * drop, r * sin(b));
}
mat3 bendBasis(vec3 p)
{
	float a = clamp(p.x * uWorld.z, -PI, PI);
	float b = clamp(p.z * uWorld.z, -PI * 0.5, PI * 0.5);
	return mat3(vec3(cos(a), -sin(a), 0.0),
			vec3(cos(b) * sin(a), cos(b) * cos(a), sin(b)),
			vec3(-sin(b) * sin(a), -sin(b) * cos(a), cos(b)));
}
/* mountains that close off the poles, past the edge of the map */
float polarWall(float y)
{
	float d = max(max(-y, y - uWorld.y), 0.0);
	float s = smoothstep(0.0, 70.0, d);
	return s * 46.0;
}
);

/* needs: uNoise */
static const char glslSky[] = SL(
uniform sampler2D uNoise; /* fbm, cracks, gradient */

float cloudAt(vec2 m)
{
	vec2 t = vec2(uCam.w * 0.6, uCam.w * 0.15);
	float n = texture(uNoise, (m + t) / 242.0).r * 0.62
			+ texture(uNoise, (m + t * 1.7) / 88.0).r * 0.28
			+ texture(uNoise, (m + t * 2.3) / 22.0).r * 0.10;
	return smoothstep(0.72 - uLiq.z * 0.48, 0.96 - uLiq.z * 0.46, n);
}

/* sky without clouds or stars; dir in local (unbent) frame */
vec3 skyColor(vec3 d)
{
	float h = max(d.y, 0.0);
	float s = max(dot(d, uSun.xyz), 0.0);
	vec3 c = mix(uHorizon.rgb, uZenith.rgb, 1.0 - exp(-h * 3.4));
	c += uSunCol.rgb * uZenith.w * (0.22 * pow(s, 6.0) + 0.5 * pow(s, 60.0))
			* (0.4 + 0.6 * exp(-h * 2.0));
	c += vec3(0.7, 0.8, 1.0) * uMisc.z * (0.15 + 0.35 * uZenith.w);
	return c;
}

/* how much air is between the camera and a point at height y */
float airAmount(float y, float dist)
{
	const float H = 46.0;
	float y0 = max(uCam.z, 0.0) / H;
	float y1 = max(y, 0.0) / H;
	float dy = y1 - y0;
	float avg = abs(dy) < 0.001 ? exp(-y0) : (exp(-y0) - exp(-y1)) / dy;
	return 1.0 - exp(-uHorizon.w * dist * avg);
}

vec3 applyFog(vec3 c, vec3 pos, float y, vec3 up)
{
	vec3 v = pos - vec3(0.0, uCam.z, 0.0);
	float dist = length(v);
	vec3 d = v / dist;
	float lit = smoothstep(-0.25, 0.35, dot(up, uSun.xyz));
	vec3 fd = normalize(vec3(d.x, max(d.y, 0.0) + 0.03, d.z));
	return mix(c, skyColor(fd) * lit, airAmount(y, dist));
}
);

/* needs: uNormal (nx, nz, ao, raw height) */
static const char glslLight[] = SL(
uniform sampler2D uNormal;
uniform sampler2DShadow uShadow;

vec2 mapUV(vec2 m) { return m / uWorld.xy; }

float rawHeight(vec2 m, float lod)
{
	return textureLod(uNormal, mapUV(m), lod).a + polarWall(m.y);
}

/* terrain self-shadowing: march towards the sun over the height map */
float terrainShadow(vec3 rel, int steps)
{
	float vis = 1.0;
	float t = 1.2;
	float g = steps > 12 ? 1.21 : 1.42;
	vec2 m = uCam.xy + rel.xz;
	for (int i = 0; i < steps; ++i)
	{
		float h = max(rawHeight(m + uSun.xz * t, log2(t) * 0.55), uWorld.w);
		float d = rel.y + uSun.y * t - h;
		vis = min(vis, 0.5 + 0.5 * clamp(d * 9.0 / t, -1.0, 1.0));
		t *= g;
	}
	return smoothstep(0.05, 0.9, vis);
}

float objectShadow(vec3 pos)
{
	vec4 s = uShadowVP * vec4(pos, 1.0);
	vec3 c = s.xyz * 0.5 + 0.5;
	if (any(lessThan(c, vec3(0.0))) || any(greaterThan(c, vec3(1.0))))
		return 1.0;
	float r = 0.0;
	float e = 1.5 / 2048.0;
	for (int i = -1; i <= 1; ++i)
		for (int j = -1; j <= 1; ++j)
			r += texture(uShadow, vec3(c.xy + vec2(i, j) * e, c.z - 0.0010));
	r /= 9.0;
	float edge = max(abs(c.x - 0.5), abs(c.y - 0.5)) * 2.0;
	return mix(r, 1.0, smoothstep(0.8, 1.0, edge));
}

vec3 pointLights(vec3 rel, vec3 n, vec3 v, float gloss, inout vec3 spec)
{
	vec3 c = vec3(0.0);
	for (int i = 0; i < 8; ++i)
	{
		if (uLightPos[i].w <= 0.0)
			continue;
		vec3 l = uLightPos[i].xyz - rel;
		float d2 = dot(l, l);
		float r = uLightPos[i].w;
		float att = max(1.0 - d2 / (r * r), 0.0);
		att = att * att * 60.0 / (d2 + 20.0);
		l /= sqrt(d2 + 0.001);
		c += uLightCol[i].rgb * att * max(dot(n, l) * 0.8 + 0.2, 0.0);
		vec3 h = normalize(l + v);
		spec += uLightCol[i].rgb * att * gloss
				* pow(max(dot(n, h), 0.0), 8.0 + 90.0 * gloss);
	}
	return c;
}
);

/* ------------------------------- Baking -------------------------------- */

static const char vsFull[] = SL(
out vec2 vUV;
void main()
{
	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
	vUV = p;
	gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
);

static const char glslPNoise[] = SL(
uniform float uSeed;
vec2 hash2(vec2 p)
{
	vec3 q = fract(vec3(p.xyx + uSeed) * vec3(0.1031, 0.1030, 0.0973));
	q += dot(q, q.yzx + 33.33);
	return fract((q.xx + q.yz) * q.zy);
}
/* gradient noise, periodic in per */
float pnoise(vec2 p, vec2 per)
{
	vec2 i = floor(p); vec2 f = p - i;
	vec2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
	vec2 a = hash2(mod(i, per)) * 2.0 - 1.0;
	vec2 b = hash2(mod(i + vec2(1, 0), per)) * 2.0 - 1.0;
	vec2 c = hash2(mod(i + vec2(0, 1), per)) * 2.0 - 1.0;
	vec2 d = hash2(mod(i + vec2(1, 1), per)) * 2.0 - 1.0;
	return mix(mix(dot(a, f), dot(b, f - vec2(1, 0)), u.x),
			mix(dot(c, f - vec2(0, 1)), dot(d, f - vec2(1, 1)), u.x), u.y);
}
float pfbm(vec2 p, vec2 per, int oct)
{
	float s = 0.0; float a = 0.5;
	for (int i = 0; i < oct; ++i)
	{
		s += a * pnoise(p, per);
		p *= 2.0; per *= 2.0; a *= 0.5;
	}
	return s;
}
float ridged(vec2 p, vec2 per, int oct)
{
	float s = 0.0; float a = 0.5; float w = 1.0;
	for (int i = 0; i < oct; ++i)
	{
		float n = 1.0 - abs(pnoise(p, per)) * 2.2;
		n = max(n, 0.0); n *= n * w;
		w = clamp(n * 1.6, 0.0, 1.0);
		s += a * n;
		p *= 2.0; per *= 2.0; a *= 0.5;
	}
	return s;
}
);

static const char fsNoise[] = SL(
in vec2 vUV;
out vec4 o;
float h(vec2 p) { return pfbm(p * 8.0, vec2(8.0), 6) * 0.85 + 0.5; }
void main()
{
	const float e = 1.0 / 1024.0;
	float a = h(vUV);
	vec2 g = vec2(h(vUV + vec2(e, 0)) - a, h(vUV + vec2(0, e)) - a) * 60.0;
	/* cracks: distance between the two nearest cell borders */
	vec2 p = vUV * 7.0;
	p += vec2(pnoise(vUV * 28.0, vec2(28.0)),
			pnoise(vUV * 28.0 + 7.0, vec2(28.0))) * 0.35;
	vec2 i = floor(p); vec2 f = p - i;
	float d1 = 9.0; float d2 = 9.0;
	for (int y = -1; y <= 1; ++y)
		for (int x = -1; x <= 1; ++x)
		{
			vec2 c = vec2(x, y);
			vec2 r = c + hash2(mod(i + c, 7.0)) - f;
			float d = length(r);
			if (d < d1) { d2 = d1; d1 = d; } else d2 = min(d2, d);
		}
	o = vec4(a, clamp((d2 - d1) * 1.6, 0.0, 1.0), g * 0.5 + 0.5);
}
);

static const char fsHeight[] = SL(
in vec2 vUV;
out float o;
uniform sampler2D uElev;   /* 0..1 */
uniform vec2 uSize;
uniform vec4 uShape;       /* amplitude, ridges, bumps, cratered */

float el(ivec2 p)
{
	ivec2 s = textureSize(uElev, 0);
	p.x = (p.x % s.x + s.x) % s.x;
	p.y = clamp(p.y, 0, s.y - 1);
	return texelFetch(uElev, p, 0).r;
}
vec4 cubic(float t)
{
	float t2 = t * t; float t3 = t2 * t;
	return vec4(1.0 - 3.0 * t + 3.0 * t2 - t3, 4.0 - 6.0 * t2 + 3.0 * t3,
			1.0 + 3.0 * t + 3.0 * t2 - 3.0 * t3, t3) / 6.0;
}
float elev(vec2 m)
{
	m -= 0.5;
	ivec2 i = ivec2(floor(m)); vec2 f = m - vec2(i);
	vec4 wx = cubic(f.x); vec4 wy = cubic(f.y);
	float s = 0.0;
	for (int y = 0; y < 4; ++y)
		for (int x = 0; x < 4; ++x)
			s += el(i + ivec2(x - 1, y - 1)) * wx[x] * wy[y];
	return s;
}
void main()
{
	vec2 m = vUV * uSize;
	vec2 per = vec2(uSize.x, 4096.0);
	vec2 w = vec2(pfbm(m / 22.0, per / 22.0, 3),
			pfbm(m / 22.0 + 31.0, per / 22.0, 3));
	float e = elev(m + w * 7.0);
	float h = e * uShape.x;
	float up = smoothstep(0.35, 0.9, e);
	h += (ridged(m / 44.0, per / 44.0, 6) - 0.25) * uShape.y * (0.25 + up);
	h += pfbm(m / 11.0, per / 11.0, 5) * uShape.z;
	/* a few small, fresh craters */
	if (uShape.w > 0.0)
	{
		vec2 cp = m / 44.0; vec2 i = floor(cp);
		for (int y = -1; y <= 1; ++y)
			for (int x = -1; x <= 1; ++x)
			{
				vec2 c = i + vec2(x, y);
				vec2 rnd = hash2(mod(c, per / 44.0) + 91.0);
				float r = 3.0 + 9.0 * rnd.x * rnd.x;
				float d = length((c + 0.25 + 0.5 * rnd - cp) * 44.0) / r;
				float bowl = d < 1.0 ? (d * d - 1.0) * 0.5 + 0.18
						: 0.18 * exp(-(d - 1.0) * 3.2);
				h += bowl * r * 0.42 * uShape.w * step(0.35, rnd.y);
			}
	}
	o = h;
}
);

static const char fsNormal[] = SL(
in vec2 vUV;
out vec4 o;
uniform sampler2D uHeight;
uniform vec2 uSize;
uniform float uSea;
float hh(ivec2 p)
{
	ivec2 s = textureSize(uHeight, 0);
	p.x = (p.x % s.x + s.x) % s.x;
	p.y = clamp(p.y, 0, s.y - 1);
	return texelFetch(uHeight, p, 0).r;
}
void main()
{
	ivec2 p = ivec2(gl_FragCoord.xy);
	float s = float(textureSize(uHeight, 0).x) / uSize.x;
	float h = hh(p);
	vec3 n = normalize(vec3(hh(p - ivec2(1, 0)) - hh(p + ivec2(1, 0)),
			2.0 / s, hh(p - ivec2(0, 1)) - hh(p + ivec2(0, 1))));
	/* open sky, roughly */
	float occ = 0.0;
	for (int i = 0; i < 16; ++i)
	{
		float a = float(i) * 2.39996;
		float r = 1.5 + float(i) * 1.1;
		float d = hh(p + ivec2(vec2(cos(a), sin(a)) * r * s)) - h;
		occ += clamp(d / r, 0.0, 1.2);
	}
	o = vec4(n.x, n.z, clamp(1.0 - occ / 16.0 * 1.15, 0.15, 1.0), h);
}
);

/* ------------------------------- Terrain ------------------------------- */

static const char vsTerrain[] = SL(
layout(location = 0) in vec2 aGrid;
uniform sampler2D uHeight;
uniform vec4 uGrid;     /* offset from camera, spacing, half size */
out vec2 vMap;
out vec3 vRel;
out vec3 vPos;

float hAt(ivec2 p)
{
	ivec2 s = textureSize(uHeight, 0);
	p.x = (p.x % s.x + s.x) % s.x;
	/* mirror past the poles */
	p.y = abs(p.y);
	if (p.y > s.y - 1) p.y = 2 * (s.y - 1) - p.y;
	return texelFetch(uHeight, ivec2(p.x, clamp(p.y, 0, s.y - 1)), 0).r;
}
float heightAt(vec2 m)
{
	vec2 t = m * vec2(textureSize(uHeight, 0)) / uWorld.xy - 0.5;
	ivec2 i = ivec2(floor(t)); vec2 f = t - vec2(i);
	return mix(mix(hAt(i), hAt(i + ivec2(1, 0)), f.x),
			mix(hAt(i + ivec2(0, 1)), hAt(i + ivec2(1, 1)), f.x), f.y);
}
void main()
{
	/* blend to the next coarser grid towards the edge */
	vec2 g = aGrid;
	vec2 r = uGrid.xy + g * uGrid.z;
	float edge = max(abs(r.x), abs(r.y)) / (uGrid.w * uGrid.z);
	float m = clamp((edge - 0.72) / 0.2, 0.0, 1.0);
	g -= fract(g * 0.5) * 2.0 * m;
	r = uGrid.xy + g * uGrid.z;

	vMap = uCam.xy + r;
	float h = heightAt(vMap) + polarWall(vMap.y);
	if (uLiq.x > 0.5)
		h = max(h, uWorld.w + 0.05 * sin(vMap.x * 0.35 + uCam.w * 1.3)
				* cos(vMap.y * 0.3 + uCam.w));
	for (int i = 0; i < 4; ++i)
		if (uQuake[i].w > 0.0)
		{
			float d = length(r - uQuake[i].xy) - uQuake[i].z;
			h += uQuake[i].w * exp(-d * d * 0.06) * cos(d * 0.9);
		}
	vRel = vec3(r.x, h, r.y);
	vPos = bend(vRel);
	gl_Position = uVP * vec4(vPos, 1.0);
}
);

static const char fsTerrain[] = SL(
in vec2 vMap;
in vec3 vRel;
in vec3 vPos;
out vec4 o;
uniform sampler2D uColor;
uniform vec4 uHole;   /* centre offset, half size of the finer level */

uniform sampler2D uLand;
vec3 mapColor(sampler2D T, vec2 m)
{
	/* break up the 4x scaled colour map */
	vec2 w = texture(uNoise, m / 22.0).ba - 0.5;
	vec2 w2 = texture(uNoise, m / 88.0).ba - 0.5;
	m += w * 3.0 + w2 * 5.0;
	vec2 px = 1.0 / uWorld.xy;
	vec2 uv = m * px;
	return (texture(T, uv).rgb * 2.0
			+ texture(T, uv + px * vec2(1.1, 0.4)).rgb
			+ texture(T, uv + px * vec2(-0.4, 1.1)).rgb
			+ texture(T, uv + px * vec2(-1.1, -0.4)).rgb
			+ texture(T, uv + px * vec2(0.4, -1.1)).rgb) / 6.0;
}
vec3 heatRamp(float t)
{
	return vec3(1.0, 0.0, 0.0) * smoothstep(0.0, 0.5, t) * 1.4
			+ vec3(0.8, 0.42, 0.0) * smoothstep(0.35, 0.85, t) * 1.8
			+ vec3(0.4, 0.5, 0.25) * smoothstep(0.8, 1.0, t) * 2.0;
}
void main()
{
	if (max(abs(vRel.x - uHole.x), abs(vRel.z - uHole.y)) < uHole.z)
		discard;

	mat3 B = bendBasis(vRel);
	vec3 V = vec3(0.0, uCam.z, 0.0) - vPos;
	float dist = length(V);
	V /= dist;

	vec4 nt = texture(uNormal, mapUV(vMap));
	float raw = nt.a + polarWall(vMap.y);
	vec3 n = vec3(nt.x, 0.0, nt.y);
	if (vMap.y < 0.0 || vMap.y > uWorld.y)
	{	/* mirrored, plus the slope of the wall */
		n.z = -n.z;
		n.z -= (polarWall(vMap.y + 1.0) - polarWall(vMap.y - 1.0)) * 0.35;
	}
	n.xz *= mix(1.0, relief(), 0.6);
	n.y = sqrt(max(1.0 - dot(n, n), 0.04));
	float ao = nt.b;
	float slope = n.y;

	vec4 d0 = texture(uNoise, vMap / 88.0);
	vec4 d1 = texture(uNoise, vMap / 22.0);
	vec4 d2 = texture(uNoise, vMap / 5.5 + 0.37);
	vec4 d3 = texture(uNoise, vMap / 1.375 + 0.71);

	bool wet = uLiq.x > 0.5 && raw < uWorld.w;
	vec3 base = wet ? mapColor(uColor, vMap) : mapColor(uLand, vMap);
	if (wet && uLiq.x < 1.5)
		base = mix(base, vec3(0.02, 0.10, 0.22), 0.6);
	vec3 col;
	vec3 emit = vec3(0.0);
	float gloss = 0.0;
	float lum = dot(base, vec3(0.3, 0.55, 0.15));

	if (!wet)
	{
		float near = 1.0 - smoothstep(60.0, 240.0, dist);
		vec2 g = (d1.ba - 0.5) * 0.9 + (d2.ba - 0.5) * 0.75 * (0.4 + 0.6 * near)
				+ (d3.ba - 0.5) * 0.55 * near;
		n = normalize(n - vec3(g.x, 0.0, g.y) * 0.75);

		col = base * (0.62 + 0.45 * d1.r + 0.4 * d2.r);
		col *= 0.8 + 0.4 * d3.r;
		col *= mix(0.82, 1.15, d0.r);
		float rock = smoothstep(0.86, 0.62, slope + (d2.r - 0.5) * 0.25);
		vec3 rockCol = mix(base, vec3(lum), 0.45) * (0.32 + 0.45 * d2.g);
		col = mix(col, rockCol, rock);
		/* pebbly speckle */
		col *= 1.0 - 0.35 * near * smoothstep(0.62, 0.8, d3.r);
		/* dry cracks */
		float ck = 1.0 - smoothstep(0.02, 0.13, d1.g);
		float ck2 = 1.0 - smoothstep(0.02, 0.10, d2.g);
		float cr = max(ck, ck2 * near * 0.7) * uMisc.y * (1.0 - rock);
		col *= 1.0 - 0.72 * cr;
		/* glowing fissures on hot worlds */
		float hot = uLiq.y * ck * smoothstep(0.45, 0.6, d0.r + 0.1);
		emit += heatRamp(hot * (0.65 + 0.35 * sin(uCam.w * 0.8
				+ d0.r * 30.0))) * 1.5;
		/* frost gathers on level ground */
		float fr = uMisc.x * smoothstep(0.72, 0.95, slope)
				* smoothstep(0.35, 0.62, d1.r * 0.5 + d0.r * 0.6);
		col = mix(col, vec3(0.72, 0.8, 0.9), fr * 0.8);
		gloss = 0.05 + fr * 0.4;
		if (uLiq.x > 0.5)
		{	/* damp shore */
			float sh = 1.0 - smoothstep(0.0, 1.4, raw - uWorld.w);
			col *= 1.0 - 0.5 * sh;
			gloss += 0.5 * sh;
			if (uLiq.x > 3.5)
				emit += vec3(1.6, 0.3, 0.03) * sh * sh;
		}
	}
	else
	{
		float depth = uWorld.w - raw;
		float t = uCam.w;
		float calm = uLiq.x > 2.5 ? 0.3 : 1.0;
		vec2 g = (texture(uNoise, (vMap + vec2(t * 1.4, t * 0.5)) / 22.0).ba
				+ texture(uNoise, (vMap - vec2(t * 0.7, t * 1.3)) / 11.0).ba
				- 1.0) * 0.45
				+ (texture(uNoise, (vMap + vec2(-t, t * 0.8)) / 2.75).ba - 0.5)
				* 0.35 * exp(-dist * 0.02);
		g *= 1.0 / (1.0 + dist * 0.004);
		n = normalize(vec3(-g.x * calm, 1.6, -g.y * calm));
		ao = 1.0;
		if (uLiq.x < 1.5) /* water */
		{
			col = mix(base, vec3(0.01, 0.06, 0.12), 0.45)
					* mix(1.1, 0.28, smoothstep(0.0, 7.0, depth));
			float foam = smoothstep(0.55, 0.0, depth
					+ 0.35 * sin(t * 1.4 + d1.r * 14.0) + d2.r * 0.4 - 0.1);
			foam *= 1.0 - smoothstep(150.0, 420.0, dist);
			col = mix(col, vec3(0.75, 0.8, 0.82), foam * 0.7);
			gloss = 0.95 - 0.7 * foam;
		}
		else if (uLiq.x < 2.5) /* acid */
		{
			col = base * mix(1.0, 0.5, smoothstep(0.0, 6.0, depth));
			float bub = smoothstep(0.64, 0.72, texture(uNoise,
					vMap / 5.5 + vec2(0.0, t * 0.05)).r);
			emit += base * (0.12 + 0.5 * bub);
			gloss = 0.85;
		}
		else if (uLiq.x < 3.5) /* hydrocarbons */
		{
			float f = pow(1.0 - max(dot(V, B * n), 0.0), 2.0);
			col = vec3(0.012, 0.010, 0.014) + base * 0.05;
			col += (0.5 + 0.5 * cos(6.28 * (vec3(0.0, 0.33, 0.67) + d0.r * 3.0
					+ f * 2.0))) * 0.05;
			gloss = 1.0;
		}
		else /* lava */
		{
			vec2 fl = vMap + (texture(uNoise, vMap / 44.0
					+ t * 0.004).ba - 0.5) * 16.0;
			vec4 a = texture(uNoise, fl / 44.0 + vec2(t * 0.004, 0.0));
			vec4 b = texture(uNoise, fl / 11.0 - vec2(0.0, t * 0.010));
			float crust = smoothstep(0.05, 0.42, a.g * 0.7 + b.g * 0.35
					+ (b.r - 0.5) * 0.5);
			crust *= smoothstep(-0.5, 2.5, depth) * 0.35 + 0.65;
			col = vec3(0.03, 0.022, 0.02) * (0.6 + b.r);
			emit += heatRamp(1.0 - crust * 0.93) * 2.1;
			n = normalize(vec3(-(b.b - 0.5) * 0.9, 1.0, -(b.a - 0.5) * 0.9));
			gloss = 0.25;
		}
	}

	vec3 up = B[1];
	vec3 N = normalize(B * n);
	vec3 L = uSun.xyz;
	float day = smoothstep(-0.22, 0.25, dot(up, L));
	float ndl = max(dot(N, L), 0.0);
	float alt = uAmb.w;

	float sh = 1.0;
	if (ndl > 0.0 && dist < 420.0 && alt < 200.0)
	{
		sh = terrainShadow(vec3(vRel.x, max(vRel.y, raw) + 0.15, vRel.z), 22);
		sh = mix(sh, 1.0, smoothstep(280.0, 420.0, dist));
		sh = mix(sh, 1.0, smoothstep(110.0, 200.0, alt));
		sh *= objectShadow(vPos);
	}
	if (uLiq.z > 0.02)
		sh *= 1.0 - 0.6 * cloudAt(vMap + uSun.xz / uSun.y * uLiq.w);

	vec3 sun = uSunCol.rgb * uSun.w * sh;
	vec3 amb = uAmb.rgb * day * ao * (0.65 + 0.35 * n.y);
	amb += base * uAmb.rgb * (1.0 - ao) * 0.5;
	vec3 spec = vec3(0.0);
	vec3 pl = pointLights(vRel, n, normalize(vec3(-vRel.x, uCam.z - vRel.y,
			-vRel.z)), gloss * 0.5, spec);
	vec3 c = col * (sun * ndl + amb + pl + vec3(0.5, 0.6, 0.9) * uMisc.z * 2.0);

	if (gloss > 0.2)
	{
		vec3 R = reflect(-V, N);
		float f = 0.03 + 0.97 * pow(1.0 - max(dot(N, V), 0.0), 5.0);
		vec3 lr = R * B; /* to the local frame */
		vec3 env = skyColor(vec3(lr.x, abs(lr.y) + 0.02, lr.z)) * day;
		if (uLiq.z > 0.02 && lr.y > 0.03)
			env = mix(env, (uAmb.rgb + uSunCol.rgb * 0.5) * 0.9,
					cloudAt(vMap + lr.xz / lr.y * uLiq.w) * 0.8);
		c = mix(c, env, clamp(f * gloss, 0.0, 1.0));
		vec3 H = normalize(L + V);
		float sp = pow(max(dot(N, H), 0.0), 40.0 + 500.0 * gloss * gloss);
		spec += sun * sp * gloss * gloss * (wet ? 5.0 : 0.6);
	}
	c += spec + emit;
	c = applyFog(c, vPos, vRel.y, up);

	/* cloud tops, seen from above */
	if (uLiq.z > 0.02 && uCam.z > uLiq.w)
	{
		vec3 lv = V * B;
		vec2 off = lv.xz / max(lv.y, 0.25) * uLiq.w * 0.6;
		float cl = cloudAt(vMap + off);
		float cs = cloudAt(vMap + off + uSun.xz * 7.0);
		vec3 cc = uSunCol.rgb * uSun.w * max(dot(up, L) + 0.12, 0.0)
				* (1.0 - 0.55 * cs) * 0.42 + uAmb.rgb * day * 0.8;
		c = mix(c, cc * mix(vec3(1.0), uHorizon.rgb * 1.6 + 0.2, 0.35),
				cl * 0.92 * smoothstep(uLiq.w, uLiq.w * 1.5, uCam.z));
	}
	o = vec4(c, 1.0);
}
);

/* --------------------------------- Sky --------------------------------- */

static const char vsSky[] = SL(
out vec3 vDir;
void main()
{
	vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
	vec4 d = uInvVP * vec4(p, 1.0, 1.0);
	vDir = d.xyz / d.w;
	gl_Position = vec4(p, 0.99999, 1.0);
}
);

static const char fsSky[] = SL(
in vec3 vDir;
out vec4 o;
float h13(vec3 p)
{
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}
vec3 stars(vec3 d)
{
	vec3 c = vec3(0.0);
	float px = length(fwidth(d));
	for (int l = 0; l < 3; ++l)
	{
		float s = l == 0 ? 60.0 : l == 1 ? 130.0 : 260.0;
		vec3 q = d * s;
		vec3 i = floor(q);
		vec3 r = vec3(h13(i), h13(i + 17.1), h13(i + 41.7));
		if (r.x > (l == 0 ? 0.975 : l == 1 ? 0.985 : 0.988))
		{
			vec3 p = normalize(i + 0.25 + 0.5 * vec3(r.y, r.z,
					fract(r.y * 7.0 + r.z)));
			float a = length(d - p) * s;
			float w = max(px * s * 1.1, 0.04);
			float b = pow(fract(r.x * 971.0), 5.0) * (l == 0 ? 4.0 : 1.6)
					+ 0.10;
			vec3 tint = mix(vec3(1.0, 0.75, 0.5), vec3(0.6, 0.75, 1.0), r.z);
			c += tint * b * smoothstep(w * 1.2, 0.0, a) * (l == 0 ? 1.6 : 0.8);
		}
	}
	/* a band of dust and unresolved stars */
	float band = exp(-pow(dot(d, normalize(vec3(0.4, 0.5, 0.76))), 2.0) * 9.0);
	vec2 uv = vec2(atan(d.z, d.x) / PI, d.y);
	float n = texture(uNoise, uv * 1.0).r * texture(uNoise, uv * 3.0 + 0.3).r;
	c += band * n * mix(vec3(0.05, 0.06, 0.14), vec3(0.16, 0.08, 0.10),
			texture(uNoise, uv * 0.5 + 0.5).r) * 1.1;
	return c;
}
void main()
{
	vec3 d = normalize(vDir);
	vec3 c = stars(d) * uSunCol.w;

	float s = dot(d, uSun.xyz);
	float disc = smoothstep(0.99955, 0.99975, s);
	vec3 sunc = uSunCol.rgb * (disc * 30.0 + 0.9 * pow(max(s, 0.0), 900.0)
			+ 0.05 * pow(max(s, 0.0), 40.0));
	/* the horizon hides the sun in flat space */
	c += sunc * (1.0 - 0.75 * clamp(uZenith.w * 0.35, 0.0, 1.0));

	float low = 1.0 - smoothstep(60.0, 230.0, uCam.z);
	c = c + skyColor(vec3(d.x, max(d.y, 0.0), d.z)) * low;

	/* glowing rim of the atmosphere from orbit */
	float R = 1.0 / uWorld.z;
	vec3 C = vec3(0.0, uCam.z + R, 0.0);   /* camera relative to centre */
	float b = -dot(C, d);
	if (b > 0.0)
	{
		vec3 q = C + d * b;
		float e = length(q) - R;
		float lit = smoothstep(-0.3, 0.45, dot(normalize(q), uSun.xyz));
		float rim = exp(-max(e - 4.0, 0.0) / 6.5) * min(uZenith.w * 1.3, 1.6);
		c += (uHorizon.rgb * 0.9 + uZenith.rgb * 0.9) * rim * lit
				* (1.0 - low);
	}

	/* clouds from below */
	if (uLiq.z > 0.02 && uCam.z < uLiq.w && d.y > 0.015)
	{
		float dh = uLiq.w - uCam.z;
		float t = dh / (d.y + 0.06);
		vec2 m = uCam.xy + d.xz * t;
		float a = cloudAt(m);
		float th = cloudAt(m + uSun.xz * 9.0);
		vec3 cc = uSunCol.rgb * uSun.w * (0.42 - 0.27 * th)
				* (0.6 + 1.4 * pow(max(s, 0.0), 5.0) * (1.0 - a * 0.7))
				+ uAmb.rgb * 0.9 + vec3(0.8, 0.85, 1.0) * uMisc.z * 1.6;
		cc *= mix(vec3(1.0), uHorizon.rgb * 1.5 + 0.25, 0.4);
		a *= smoothstep(0.015, 0.14, d.y) * smoothstep(0.0, 25.0, dh);
		c = mix(c, cc, a * 0.94);
	}
	o = vec4(c, 1.0);
}
);

/* ------------------------------- Objects ------------------------------- */

static const char vsObject[] = SL(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 aCol;
layout(location = 3) in vec4 aMat;
layout(location = 4) in vec4 aInst;   /* rocks: x, z, y, scale */
layout(location = 5) in vec4 aInst2;  /* rocks: yaw, tint, tilt, - */
uniform mat4 uPart;
uniform vec4 uObj;     /* flat offset, heading */
uniform vec4 uObj2;    /* scale xz, scale y, instanced, shadow pass */
out vec3 vRel;
out vec3 vPos;
out vec3 vNrm;         /* flat space */
out vec3 vObj;
out vec3 vObjN;
out vec4 vCol;
out vec4 vMat;
void main()
{
	vec3 p; vec3 n; vec3 at; float h;
	if (uObj2.z > 0.5)
	{
		p = aPos * aInst.w;
		n = aNrm;
		float ct = cos(aInst2.z); float st = sin(aInst2.z);
		p.xy = mat2(ct, st, -st, ct) * p.xy;
		n.xy = mat2(ct, st, -st, ct) * n.xy;
		at = aInst.xyz;
		h = aInst2.x;
		vCol = vec4(aCol.rgb * aInst2.y, 1.0);
	}
	else
	{
		p = (uPart * vec4(aPos, 1.0)).xyz * uObj2.xyx;
		n = mat3(uPart) * aNrm;
		n = normalize(n / uObj2.xyx);
		at = uObj.xyz;
		h = uObj.w;
		vCol = vec4(pow(aCol.rgb, vec3(2.2)), 1.0);
	}
	vObjN = aNrm;
	vObj = aPos * (uObj2.z > 0.5 ? aInst.w : 1.0);
	float c = cos(h); float s = sin(h);
	/* heading is clockwise from north (-z) */
	p.xz = vec2(p.x * c - p.z * s, p.x * s + p.z * c);
	n.xz = vec2(n.x * c - n.z * s, n.x * s + n.z * c);
	vRel = at + p;
	vNrm = n;
	vMat = aMat;
	vPos = bend(vRel);
	gl_Position = (uObj2.w > 0.5 ? uShadowVP : uVP) * vec4(vPos, 1.0);
}
);

static const char fsShadow[] = SL(void main() {});

static const char fsObject[] = SL(
in vec3 vRel;
in vec3 vPos;
in vec3 vNrm;
in vec3 vObj;
in vec3 vObjN;
in vec4 vCol;
in vec4 vMat;
out vec4 o;
uniform vec4 uFlash;
uniform vec4 uObj2;
uniform sampler2D uColor;
void main()
{
	mat3 B = bendBasis(vRel);
	vec3 n = normalize(vNrm);
	vec3 V = normalize(vec3(-vRel.x, uCam.z - vRel.y, -vRel.z));

	/* surface texture, projected along all three axes */
	vec3 a = pow(abs(normalize(vObjN)), vec3(5.0));
	a /= a.x + a.y + a.z;
	vec4 g = texture(uNoise, vObj.zy / 7.0) * a.x
			+ texture(uNoise, vObj.xz / 7.0) * a.y
			+ texture(uNoise, vObj.xy / 7.0) * a.z;
	vec4 g2 = texture(uNoise, vObj.zy / 2.1 + 0.3) * a.x
			+ texture(uNoise, vObj.xz / 2.1 + 0.3) * a.y
			+ texture(uNoise, vObj.xy / 2.1 + 0.3) * a.z;
	float grain = vMat.a;
	vec3 t1 = normalize(cross(n, vec3(0.31, 0.9, 0.29)));
	vec3 t2 = cross(n, t1);
	vec2 bump = (g.ba - 0.5) * 0.8 + (g2.ba - 0.5) * 0.9;
	vec3 ng = n;
	n = normalize(n + (t1 * bump.x + t2 * bump.y) * (0.10 + grain * 0.75));

	vec3 col = vCol.rgb;
	if (uObj2.z > 0.5)
	{
		vec3 gc = texture(uColor, mapUV(uCam.xy + vRel.xz)).rgb;
		col *= mix(gc, vec3(dot(gc, vec3(0.33))), 0.4) * 0.9;
		float fr = uMisc.x * smoothstep(0.5, 0.8, n.y);
		col = mix(col, vec3(0.7, 0.78, 0.88), fr * 0.7);
	}
	col *= mix(1.0, 0.45 + 0.6 * g.r + 0.5 * g2.r, 0.35 + 0.65 * grain);
	float gloss = vMat.r * (0.85 + 0.3 * (g.r - 0.5));
	float metal = vMat.g;

	vec3 L = uSun.xyz;
	float ndl = dot(n, L);
	float sh = terrainShadow(vRel + vec3(0.0, 0.4, 0.0), 9);
	float ngl = dot(ng, L);
	sh *= mix(1.0, objectShadow(vPos + ng * (0.22 + 0.5 * (1.0 - abs(ngl)))
			+ L * 0.12), smoothstep(-0.05, 0.30, ngl));
	vec3 sun = uSunCol.rgb * uSun.w * sh;
	float skin = (1.0 - metal) * (0.2 + 0.25 * gloss);
	float wrap = max((ndl + skin) / (1.0 + skin), 0.0);
	float ground = max(rawHeight(uCam.xy + vRel.xz, 1.0), uWorld.w);
	float ao = 0.45 + 0.55 * smoothstep(0.0, 6.0, vRel.y - ground + n.y * 3.0);
	if (uObj2.z > 0.5)
		ao = 0.75 + 0.25 * n.y;
	vec3 amb = uAmb.rgb * (0.62 + 0.38 * n.y) * ao;

	vec3 spec = vec3(0.0);
	vec3 pl = pointLights(vRel, n, V, gloss, spec);
	vec3 c = col * (1.0 - metal * 0.75) * (sun * wrap + amb + pl
			+ vec3(0.5, 0.6, 0.9) * uMisc.z * 2.0);

	vec3 R = reflect(-V, n);
	float ndv = max(dot(n, V), 0.0);
	float fres = pow(1.0 - ndv, 5.0);
	vec3 f0 = mix(vec3(0.04), col, metal);
	vec3 F = f0 + (max(vec3(gloss), f0) - f0) * fres;
	vec3 env = R.y > 0.0 ? skyColor(R) + uAmb.rgb * 0.35
			: uAmb.rgb * 0.45;
	env = mix(uAmb.rgb, env, gloss) * ao;
	vec3 H = normalize(L + V);
	float pw = exp2(2.0 + gloss * 8.0);
	spec += sun * F * pow(max(dot(n, H), 0.0), pw) * (pw + 8.0) / 26.0
			* step(0.0, ndl);
	c += env * F * (0.35 + 0.65 * gloss) + spec;
	/* light leaking around soft edges */
	c += col * uAmb.rgb * pow(1.0 - ndv, 3.0) * (1.0 - metal) * 0.6;
	c += vCol.rgb * vMat.b * (2.4 + 1.2 * fres);
	c = mix(c, uFlash.rgb, uFlash.a);
	c = applyFog(c, vPos, vRel.y, B[1]);
	o = vec4(c, 1.0);
}
);

/* ------------------------------ Particles ------------------------------ */

static const char vsPart[] = SL(
layout(location = 0) in vec4 aPos;   /* flat position, - */
layout(location = 1) in vec4 aCol;   /* premultiplied, a = 0: additive */
layout(location = 2) in vec4 aUV;    /* uv, shape, fog */
out vec4 vCol;
out vec4 vUV;
out vec3 vPos;
out float vY;
void main()
{
	vPos = bend(aPos.xyz);
	vCol = aCol;
	vUV = aUV;
	vY = aPos.y;
	gl_Position = uVP * vec4(vPos, 1.0);
}
);

static const char fsPart[] = SL(
in vec4 vCol;
in vec4 vUV;
in vec3 vPos;
in float vY;
out vec4 o;
void main()
{
	float a;
	if (vUV.z < 0.5)        /* glow */
	{
		float r = length(vUV.xy);
		a = max(1.0 - r, 0.0); a = a * a * (1.0 + 2.0 * a);
	}
	else if (vUV.z < 1.5)   /* puff */
	{
		float r = length(vUV.xy);
		float n = texture(uNoise, vUV.xy * 0.22 + vUV.w).r;
		a = smoothstep(1.0, 0.25, r + (n - 0.5) * 1.1);
	}
	else                    /* beam */
	{
		float r = abs(vUV.x);
		a = pow(max(1.0 - r, 0.0), 2.5) + 2.2 * smoothstep(0.22, 0.08, r);
	}
	vec4 c = vCol * a;
	float fog = airAmount(vY, length(vPos - vec3(0.0, uCam.z, 0.0)));
	c.rgb *= 1.0 - fog;
	o = c;
}
);

/* ---------------------------- Post-processing -------------------------- */

static const char fsDown[] = SL(
in vec2 vUV;
out vec4 o;
uniform sampler2D uSrc;
uniform vec4 uTexel;    /* xy, threshold, - */
void main()
{
	vec2 t = uTexel.xy;
	vec3 c = texture(uSrc, vUV).rgb * 0.25
			+ (texture(uSrc, vUV + t * vec2(1, 1)).rgb
			+ texture(uSrc, vUV + t * vec2(-1, 1)).rgb
			+ texture(uSrc, vUV + t * vec2(1, -1)).rgb
			+ texture(uSrc, vUV + t * vec2(-1, -1)).rgb) * 0.1875;
	c = min(c, vec3(24.0));
	if (uTexel.z > 0.0)
	{
		float l = max(c.r, max(c.g, c.b));
		c *= smoothstep(uTexel.z * 0.6, uTexel.z * 2.2, l);
	}
	o = vec4(c, 1.0);
}
);

static const char fsUp[] = SL(
in vec2 vUV;
out vec4 o;
uniform sampler2D uSrc;
uniform vec4 uTexel;
void main()
{
	vec2 t = uTexel.xy;
	vec3 c = texture(uSrc, vUV).rgb * 4.0;
	c += (texture(uSrc, vUV + vec2(t.x, 0)).rgb
			+ texture(uSrc, vUV - vec2(t.x, 0)).rgb
			+ texture(uSrc, vUV + vec2(0, t.y)).rgb
			+ texture(uSrc, vUV - vec2(0, t.y)).rgb) * 2.0;
	c += texture(uSrc, vUV + t).rgb + texture(uSrc, vUV - t).rgb
			+ texture(uSrc, vUV + vec2(t.x, -t.y)).rgb
			+ texture(uSrc, vUV + vec2(-t.x, t.y)).rgb;
	o = vec4(c / 16.0, 1.0);
}
);

static const char fsFinal[] = SL(
in vec2 vUV;
out vec4 o;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform sampler2D uSoft;     /* very blurred scene, lights the cockpit */
uniform sampler2D uNoise;
uniform vec4 uView;    /* aspect, time, fade, cockpit offset y */
uniform vec4 uFx;      /* damage, shield, whiteout, static */
uniform vec4 uFx2;     /* entry plasma, cockpit offset x, death, dim */
uniform vec4 uWhite;   /* whiteout colour */

float hash(vec2 p)
{
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}
vec3 aces(vec3 x)
{
	return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14),
			0.0, 1.0);
}
float rbox(vec2 p, vec2 b, float r)
{
	vec2 q = abs(p) - b + r;
	return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
/* < 0 where there is glass */
float canopy(vec2 p)
{
	float as = uView.x;
	float d = rbox(p - vec2(0.0, 0.2), vec2(as - 0.015, 0.79),
			0.22);
	/* sloping dashboard */
	float dash = -0.60 + 0.055 * smoothstep(0.46, 0.24, abs(p.x)) - p.y;
	d = max(d, dash);
	/* struts */
	vec2 a = vec2(as * 0.70, 1.0);
	vec2 e = normalize(vec2(as * 0.96, -0.62) - a);
	vec2 q = vec2(abs(p.x), p.y) - a;
	float st = abs(q.x * e.y - q.y * e.x) - 0.013;
	return max(d, -st);
}
void main()
{
	float as = uView.x;
	vec2 p = (vUV * 2.0 - 1.0) * vec2(as, 1.0);
	vec2 uv = vUV;

	/* electrical noise as the cabin dies */
	float st = uFx.w;
	if (st > 0.0)
	{
		float band = hash(vec2(floor(uv.y * 60.0), floor(uView.y * 24.0)));
		uv.x += (band - 0.5) * 0.12 * st * step(0.7, band);
	}
	vec2 cc = uv - 0.5;
	float ca = 0.0012 + 0.006 * uFx.x + 0.01 * st;
	vec3 c;
	c.r = texture(uScene, uv + cc * ca).r;
	c.g = texture(uScene, uv).g;
	c.b = texture(uScene, uv - cc * ca).b;
	c += texture(uBloom, uv).rgb * 0.17;

	/* re-entry: hot gas streaming over the glass */
	if (uFx2.x > 0.0)
	{
		vec2 q = p - vec2(0.0, 0.05);
		float r = length(q); float an = atan(q.y, q.x);
		float n = texture(uNoise, vec2(an / 6.2831853 * 3.0,
				r * 0.25 - uView.y * 1.4)).r;
		float n2 = texture(uNoise, vec2(an / 6.2831853 * 8.0,
				r * 0.5 - uView.y * 2.6)).r;
		float f = smoothstep(0.35, 1.5, r) * uFx2.x;
		float s = pow(clamp(n * 0.7 + n2 * 0.6 - 0.18 + r * 0.12, 0.0, 1.0),
				2.2);
		c *= 1.0 - 0.45 * f;
		c += (vec3(2.4, 0.62, 0.10) * s + vec3(1.0, 0.75, 0.6) * s * s * s
				* 2.0) * f * 0.95;
	}
	c = mix(c, uWhite.rgb, uFx.z);
	c *= 1.0 - 0.28 * dot(cc, cc) * 2.0;

	/* hurt: the edges of the window light up, the middle stays usable */
	float edge = 0.10 + 0.75 * smoothstep(0.18, 0.62, length(cc));
	c = mix(c, vec3(1.5, 0.10, 0.04), uFx.x * edge);
	c = mix(c, vec3(0.25, 0.75, 1.5), uFx.y * edge * 0.8);

	/* the cabin itself */
	vec2 off = vec2(uFx2.y, uView.w);
	vec2 cp = p + off;
	float d = canopy(cp);
	vec3 soft = texture(uSoft, vec2(clamp(uv.x, 0.1, 0.9), 0.55)).rgb;
	float px = fwidth(p.y);
	if (d > -0.06)
	{
		/* glass picks up a little grime near the frame */
		c = mix(c, soft * 0.5, 0.25 * smoothstep(-0.06, 0.0, d));
	}
	float in_ = smoothstep(-px, px, d);
	if (in_ > 0.0)
	{
		vec2 e = vec2(0.004, 0.0);
		vec2 g = vec2(canopy(cp + e.xy) - canopy(cp - e.xy),
				canopy(cp + e.yx) - canopy(cp - e.yx)) / 0.008;
		float bev = smoothstep(0.030, 0.0, d);
		vec3 n = normalize(vec3(-g * bev * 1.4, 1.0));
		float tx = texture(uNoise, cp * 1.7).r * 0.35
				+ texture(uNoise, cp * vec2(9.0, 0.7)).r * 0.35;
		vec3 m = vec3(0.030, 0.033, 0.038) * (0.6 + tx);
		vec3 lt = soft * 0.5 + 0.02;
		c = mix(c, m * (0.6 + lt * 2.2)
				+ m * lt * 9.0 * max(dot(n, normalize(vec3(0.0, 0.9, 0.35))),
					0.0) * (0.25 + bev)
				+ lt * 0.16 * bev * bev * smoothstep(0.2, 1.0, n.y),
				in_);
		/* panel seams and rivets */
		vec2 pp = vec2(abs(cp.x), cp.y);
		float seam = min(abs(pp.x - 0.335), abs(pp.x - as * 0.93));
		if (cp.y < -0.6)
			c *= 1.0 - 0.6 * smoothstep(0.004, 0.0, seam);
		vec2 rv = vec2(abs(pp.x - 0.335) - 0.022, mod(cp.y, 0.11) - 0.055);
		if (cp.y < -0.64)
			c += (lt * 0.05 + 0.004) * smoothstep(0.0065, 0.004, length(rv));
	}

	c *= 1.0 - uFx2.w;

	c = aces(c * 0.92);
	c = pow(c, vec3(1.0 / 2.2));
	float gr = hash(gl_FragCoord.xy + fract(uView.y) * 511.0);
	c += (gr - 0.5) * (0.014 + 0.5 * st);
	c = mix(c, vec3(gr) * 0.5, st * 0.4);
	o = vec4(c * uView.z, 1.0);
}
);

/* ---------------------------------- HUD -------------------------------- */

static const char vsHud[] = SL(
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aUV;     /* uv, mode, parameter */
layout(location = 2) in vec4 aCol;
uniform vec4 uHud;                    /* aspect, offset, fade */
out vec4 vUV;
out vec4 vCol;
void main()
{
	vUV = aUV;
	vCol = aCol;
	gl_Position = vec4((aPos.x - uHud.y) / uHud.x, aPos.y - uHud.z, 0.0, 1.0);
}
);

static const char fsHud[] = SL(
in vec4 vUV;
in vec4 vCol;
out vec4 o;
uniform vec4 uHud;
uniform sampler2D uColor;
void main()
{
	float a = 1.0;
	vec3 c = vCol.rgb;
	if (vUV.z < 0.5)            /* solid */
		a = 1.0;
	else if (vUV.z < 1.5)       /* line */
	{
		float r = abs(vUV.x);
		a = smoothstep(1.0, 0.55, r);
	}
	else if (vUV.z < 2.5)       /* disc */
	{
		float r = length(vUV.xy);
		float w = fwidth(r);
		a = smoothstep(1.0, 1.0 - w * 1.5, r);
	}
	else if (vUV.z < 3.5)       /* ring, width in w */
	{
		float r = length(vUV.xy);
		float w = fwidth(r) * 1.2;
		a = smoothstep(1.0, 1.0 - w, r)
				* smoothstep(1.0 - vUV.w - w, 1.0 - vUV.w, r);
	}
	else if (vUV.z < 4.5)       /* planet map */
		c *= pow(texture(uColor, vUV.xy).rgb, vec3(1.0 / 2.2));
	else                        /* glow */
	{
		float r = max(1.0 - length(vUV.xy), 0.0);
		a = r * r;
	}
	o = vec4(c, 1.0) * a * vCol.a * uHud.w;
}
);
