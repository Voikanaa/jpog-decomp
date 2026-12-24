#pragma once

// What the graphics card runs for high-end terrain, sky and water.
namespace jpog::terrain
{

// The terrain on high end. v0 is the height, the kind of ground and the light; v1 the place in the mesh.
//
// c0: from world to clip coordinates, c4: position of the mesh, c5: scale of v0, c6 and c7: ambient colour and how much
// of the sun's to add, c8 to c13: from the world to the three volume textures, c17: from world to view, c21: the
// camera; the rest is about the air, see SetTerrainScatteringConstants.
inline constexpr const char* VERTEX_SHADER = R"(
	vs.1.1
	mov r0, v1.xxyw
	mul r0.y, c5, v0
	add r0, r0, c4
	m4x4 oPos, r0, c0
	mov r1, c7
	mad r9, v0.wwwx, r1, c6
	dp3 oT0.x, r0.xzww, c8
	dp3 oT0.y, r0.xzww, c9
	dp3 oT1.x, r0.xzww, c10
	dp3 oT1.y, r0.xzww, c11
	dp3 oT2.x, r0.xzww, c12
	dp3 oT2.y, r0.xzww, c13
	mov oT0.z, v0
	mov oT1.z, v0
	mov oT2.z, v0
	mov oT3.xw, c23.x
	add oT3.y, -r0.y, c23.w
	add r2.x, r0.y, -c32.x
	sge r2.y, r2.x, c32.w
	mul r2.x, r2.x, c32.y
	mad r2.z, r2.x, r2.y, c32.z
	mov r8, r0
	add r1, c21, -r8
	dp3 r1.w, r1, r1
	rsq r1.w, r1.w
	mul r1, r1, r1.w
	dp3 r0.x, r1, c22
	max r0.x, r0.x, c23.z
	mad r0.y, r0.x, r0.x, c23.x
	m4x4 r1, r8, c17
	mad r7.xyz, r1.z, c36.y, c36.x
	mad r7.w, r8.y, c37.y, c37.x
	min r7, r7, c36.z
	max r7, r7, c36.w
	add r7, c36.z, -r7
	max r7.z, r7.z, r7.w
	mul oT3.z, r2.z, r7.z
	mov r0.z, r1.z
	mul r1, c24, r0.z
	mul r1, r1, c23.y
	mul r3, r1, r1
	mad r1.xyz, r3.xyzz, c34.y, r1
	add r1.xyz, r1.xyzz, c34.x
	rcp r1.x, r1.x
	rcp r1.y, r1.y
	rcp r1.z, r1.z
	mov r3, r1
	mad r4.x, c26.z, r0.x, c26.y
	rsq r4.x, r4.x
	mul r4.y, r4.x, r4.x
	mul r4.x, r4.y, r4.x
	mul r0.w, r4.x, c26.x
	mul r4, c27, r0.y
	mul r5, c28, r0.w
	add r6, c23.x, -r1
	add r4, r4, r5
	mul r4, r4, r6
	mul r4, r4, c29
	mul r4, r4, c30.y
	mul r4, r4, c31
	mul r4, r4, c31.w
	mul r3, r3, c31
	mul r3, r3, c31.w
	mov r3.w, c23.x
	add r5.z, r0.z, -c33.x
	mul r5.z, r5.z, c33.y
	min r5.z, r5.z, c23.x
	max r5.z, r5.z, c33.w
	mov oD1.w, r5.z
	add r5.w, c23.x, -r5.z
	mad r9.xyz, r9, r5.w, r5.z
	mov oD0, r9
	mul oD1.xyz, r9, r4
)";

// Mixes the three volume textures, lights them and adds the air (v1).
inline constexpr const char* PIXEL_SHADER = R"(
	ps.1.1
	tex t0
	tex t1
	tex t2
	texcoord t3
	lrp r0.xyz, t2.w, t2, t0
	+ mul r0.w, v0.w, t1.w
	lrp r0, r0.w, t1, r0
	mul r0.xyz, r0, v0
	lrp r0.xyz, v1.w, v1, r0
	+ mov r0.w, t3.z
)";

// The same for the environment map, but nothing under the water.
inline constexpr const char* ENV_MAP_PIXEL_SHADER = R"(
	ps.1.1
	def c5, 1.0, 1.0, 1.0, 1.0
	tex t0
	tex t1
	tex t2
	texkill t3
	lrp r0, t2.w, t2, t0
	mul r0.w, v0.w, t1.w
	lrp r0, r0.w, t1, r0
	lrp r0.xyz, v1.w, v1, r0
	mov r0.w, c5.w
)";

// For RenderToTexture: a mesh of the terrain onto the texture of the whole.
inline constexpr const char* TEXTURE_VERTEX_SHADER = R"(
	vs.1.1
	mov r0, v1.xzyw
	mul r0.y, c5, v0
	add r0, r0, c4
	m4x4 oPos, r0, c0
	mov r1, c7
	mad oD0, v0.wwwx, r1, c6
	dp3 oT0.x, r0.xzww, c8
	dp3 oT0.y, r0.xzww, c9
	dp3 oT1.x, r0.xzww, c10
	dp3 oT1.y, r0.xzww, c11
	dp3 oT2.x, r0.xzww, c12
	dp3 oT2.y, r0.xzww, c13
	dp3 oT3.x, v1.xyww, c14
	dp3 oT3.y, v1.xyww, c15
	mov oT0.z, v0
	mov oT1.z, v0
	mov oT2.z, v0
)";

// t3 is the mask that says which quarters are transparent.
inline constexpr const char* TEXTURE_PIXEL_SHADER = R"(
	ps.1.1
	def c5, 0.1, 0.15, 0.08, 0.0
	def c7, 0.4, 1.0, 0.4, 0.5
	def c6, 0.0, 0.0, 0.0, 1.0
	tex t0
	tex t1
	tex t2
	tex t3
	lrp r1.xyz, t2.w, t2, t0
	+ sub r1.w, c6.w, v0.w
	mul r1.w, r1.w, r1.w
	sub r1.w, c6.w, r1.w
	mul r1.w, r1.w, t1.w
	lrp r0, r1.w, t1, r1
	mad r0.xyz, v0, r0, c5
	+ mul r0.w, r1.w, t3.w
)";

// The colour of the sky, from the light that the air adds. Below the horizon (c35) it is white.
inline constexpr const char* SKY_VERTEX_SHADER = R"(
	vs.1.1
	add r8, v0, c21
	m4x4 oPos, r8, c0
	add r1, c21, -r8
	dp3 r1.w, r1, r1
	rsq r1.w, r1.w
	mul r1, r1, r1.w
	dp3 r0.x, r1, c22
	max r9.x, r0.x, c23.z
	mad r0.y, r9.x, r9.x, c23.x
	m4x4 r1, r8, c17
	mov r0.z, r1.z
	mul r1, c24, r0.z
	mul r1, r1, c23.y
	mul r3, r1, r1
	mad r1.xyz, r3.xyzz, c34.y, r1
	add r1.xyz, r1.xyzz, c34.x
	rcp r1.x, r1.x
	rcp r1.y, r1.y
	rcp r1.z, r1.z
	mul r3, r1, c25
	mad r4.x, c26.z, r0.x, c26.y
	rsq r4.x, r4.x
	mul r4.y, r4.x, r4.x
	mul r4.x, r4.y, r4.x
	mul r0.w, r4.x, c26.x
	mul r4, c27, r0.y
	mul r5, c28, r0.w
	add r6, c23.x, -r1
	mov r7, c24
	add r4, r4, r5
	mul r4, r4, r6
	mul r4, r4, c29
	mul r4, r4, c30.y
	mul r4, r4, c31
	mul r4, r4, c31.w
	mul r3, r3, c30.x
	mul r3, r3, c31
	mul r3, r3, c31.w
	mad r10.y, v0.y, c35.y, c35.x
	max r10.y, r10.y, c35.w
	min r10.z, r10.y, c35.z
	add r10.y, c35.z, -r10.z
	mov oD0.w, c23.x
	mul r3.xyz, r3.xyzz, r10.z
	mad oD0.xyz, c35.z, r10.y, r3.xyzz
	mul r4.xyz, r4.xyzz, r10.z
	mad oD1.xyz, c35.w, r10.y, r4.xyzz
	add r3.z, r0.z, -c33.x
	mul oD1.w, r3.z, c33.y
	mov oT0, v1
	mov oT1, v1
)";

// Mixes two pictures of clouds and gives them the colour of the sky.
inline constexpr const char* SKY_PIXEL_SHADER = R"(
	ps.1.1
	tex t0
	tex t1
	lrp r0, c1.w, t0, t1
	mad r0.xyz, r0, v0, v1
)";

// The water: where the waves are on it, and from where it reflects.
inline constexpr const char* WATER_VERTEX_SHADER = R"(
	vs.1.1
	mov r0, v0.xzyw
	mul r0, r0, c8
	mov r2, r0
	mov r3, r2
	mov r3.y, -c9.y
	add r0.x, r0.x, c9.x
	add r0.z, r0.z, c9.z
	mul oT0.xy, r0.xzzz, c10
	m4x4 oPos, r0, c0
	m4x4 r1, r0, c4
	rcp r0.w, r1.w
	mul r1, r1, r0.w
	add r1.y, v0.w, -r1.y
	dp3 r2.w, r2, r2
	rsq r2.w, r2.w
	mul r2.xyz, r2.xyzz, r2.w
	dp3 r7.x, r2, c13
	dp3 r7.y, r2, c15
	mov r2.xy, r7.xyyy
	mov r5.x, r2.x
	mov r5.y, r2.y
	mov r5.z, r1.x
	mov r6.x, r2.y
	mov r6.y, -r2.x
	mov r6.z, r1.y
	dp3 r3.w, r3, r3
	rsq r3.w, r3.w
	mul r3.xyz, r3.xyzz, r3.w
	rcp r3.w, r3.w
	max r3.w, r3.w, c16.x
	min r3.w, r3.w, c16.y
	mad r3.w, r3.w, c16.z, c16.w
	add r3.w, v0.w, -r3.w
	mul r3.w, r3.w, r3.w
	mul r3.w, r3.w, r3.w
	mul r8.w, r3.w, c10.w
	mov r4.xyz, r3.xzyy
	mov r4.w, c12.w
	mul r4.xyz, r4.xyzz, r3.w
	mad oD0, r4, c11.x, c11.x
	mul r5.xy, r5.xyyy, r8.w
	mul r6.xy, r6.xyyy, r8.w
	mul r5.xy, r5.xyyy, c11.w
	mul r6.xy, r6.xyyy, c11.w
	mov oT1.xyz, r5.xyzz
	mov oT2.xyz, r6.xyzz
	sge oT1.w, r6.z, r6.z
	sge oT2.w, r6.z, r6.z
)";

// t0 has the slopes of the waves, t2 the environment map.
inline constexpr const char* WATER_PIXEL_SHADER = R"(
	ps.1.1
	def c6, 0.5, 0.5, 0.5, 0.5
	def c1, 0.5, 0.5, 0.5, 0.6
	def c2, 0.5, 0.5, 0.5, 0.4
	def c3, 1.0, 1.0, 1.0, 1.0
	def c4, 1.0, 1.0, 0.0, 0.0
	def c5, 1.0, 1.0, 0.0, 0.5
	def c7, 0.8, 0.8, 0.8, 1.0
	tex t0
	texm3x2pad t1, t0_bx2
	texm3x2tex t2, t0_bx2
	mul r0, c7, t2
	mul r1, c4, t0_bx2
	dp3 r1, r1, r1
	mad r1, r1, c5_bx2, t0_bx2
	dp3 r1, v0_bx2, r1
	mad r0.w, r1.w, c6.w, c6.w
	mul r0.w, r0.w, r0.w
	mad r0.w, r0.w, c1.w, c2.w
)";

// Only the texture.
inline constexpr const char* NOISE_PIXEL_SHADER = R"(
	ps.1.1
	def c6, 0.0, 0.0, 0.0, 1.0
	def c7, 0.0, 1.0, 0.0, 0.0
	tex t0
	mov r0, t0
)";

// A rectangle whose pixels read four samples around them (c60 to c63).
inline constexpr const char* WATER_STEP_VERTEX_SHADER = R"(
	vs.1.1
	dp4 oPos.x, v0, c2
	dp4 oPos.y, v0, c3
	dp4 oPos.z, v0, c4
	dp4 oPos.w, v0, c5
	add oT0, c60, v1
	add oT1, c61, v1
	add oT2, c62, v1
	add oT3, c63, v1
)";

// The average of four samples of the waves.
inline constexpr const char* BLUR_PIXEL_SHADER = R"(
	ps.1.1
	def c6, 0.0, 0.0, 1.0, 0.0
	def c7, 0.5, 0.5, 0.5, 0.5
	tex t0
	tex t1
	tex t2
	tex t3
	add_d2 r0, t0_bias, t1_bias
	add_d2 r1, t2_bias, t3_bias
	add_d2 r1, r0, r1
	add r0, r1, c7
	dp3 r1, r0, c6
	mov r0.w, r1.w
)";

// How strongly the neighbours pull at each pixel. Red is the force, green the speed and blue the height.
inline constexpr const char* STEP1_PIXEL_SHADER = R"(
	ps.1.1
	def c3, 0.5, 0.0, 0.0, 0.0
	def c4, 0.0, 1.0, 1.0, 1.0
	def c5, 1.0, 0.0, 0.0, 0.0
	def c6, 0.0, 0.0, 1.0, 0.0
	def c7, 0.5, 0.5, 0.5, 0.5
	tex t0
	tex t1
	tex t2
	tex t3
	sub r0.xyz, t1, t0
	+ sub r0.w, t2.z, t0.z
	sub r1.xyz, c7, t0
	+ sub r1.w, t3.z, t0.z
	mad r1.xyz, r1, c2, r0
	+ add r1.w, r1.w, r0.w
	add r1, r1, r1.w
	dp3 r1, r1, c6
	mad r1, r1, c5, c3
	mad r0, t0, c4, r1
)";

// Adds the force to the speed and the speed to the height.
inline constexpr const char* STEP2_PIXEL_SHADER = R"(
	ps.1.1
	def c5, 0.0, 0.5, 0.0, 0.0
	def c6, 0.0, 1.0, 0.0, 0.0
	def c7, 1.0, 0.0, 0.0, 0.0
	tex t0
	tex t1
	mov r0.xyz, t0_bias
	+ sub r0.w, t1.z, t0.z
	add t1, r0, r0.w
	dp3 t1, t1, c7
	mad r1.xyz, t1, c0, t0_bias
	+ mov t0.w, t0.z
	dp3 t1, r1, c6
	mad r0, t1, c1, t0
	mad t1, t1, c6, c5
	mad r0, r0, c4, t1
)";

// The slopes of the waves, from the differences of the heights.
inline constexpr const char* NORMAL_MAP_PIXEL_SHADER = R"(
	ps.1.1
	def c2, 0.5, 0.5, 0.0, 0.0
	def c1, 1.0, 1.0, 0.0, 0.0
	def c3, 0.0, 0.0, 1.0, 0.0
	tex t0
	tex t1
	tex t2
	tex t3
	sub_x4 r0.w, t0, t1
	mul t0.xyz, r0.w, c5
	+ sub_x4 r1.w, t3, t2
	mad r0, r1.w, c6, t0
	add_x2 r0, r0, r0
	add r0, r0, c2
	add r0, r0, c3
)";

} // namespace jpog::terrain
