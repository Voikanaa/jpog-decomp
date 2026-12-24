#include "toshi/render/ShaderAssembler.h"

#include <cstdint>
#include <doctest/doctest.h>
#include <string>
#include <vector>

using jpog::AssembleShader;
using Tokens = std::vector<std::uint32_t>;

TEST_SUITE("ShaderAssembler")
{
	TEST_CASE("a vertex shader")
	{
		CHECK(AssembleShader(R"(
			vs.1.1 ; the version comes first
			m4x4 oPos, v0, c0

			mov  oT0.xy, v2 // only two components
			add  r1, c21, -r8.xyz
		)") == Tokens{0xFFFE0101, 0x14, 0xC00F0000, 0x90E40000, 0xA0E40000, 0x01, 0xE0030000, 0x90E40002, 0x02,
		              0x800F0001, 0xA0E40015, 0x81A40008, 0xFFFF});
	}

	TEST_CASE("the address register")
	{
		CHECK(AssembleShader("vs.1.1\nmov a0.x, v1.x\nmul r3, c[a0.x + 5], v2.x\nmov r1, c[a0.x]") ==
		      Tokens{0xFFFE0101, 0x01, 0xB0010000, 0x90000001, 0x05, 0x800F0003, 0xA0E42005, 0x90000002, 0x01,
		             0x800F0001, 0xA0E42000, 0xFFFF});
	}

	TEST_CASE("a pixel shader")
	{
		CHECK(AssembleShader("ps.1.1\ndef c1, 1, 0.5, 0, -2.0\ntex t0\nadd_x2 r0, t0_bias, 1-v0\n"
		                     "+sub_x4_sat r0.a, t0_bx2, -c1.b") ==
		      Tokens{0xFFFF0101, 0x51, 0xA00F0001, 0x3F800000, 0x3F000000, 0, 0xC0000000, 0x42, 0xB00F0000, 0x02,
		             0x810F0000, 0xB2E40000, 0x96E40000, 0x40000003, 0x82180000, 0xB4E40000, 0xA1AA0001, 0xFFFF});
	}

	TEST_CASE("mistakes")
	{
		CHECK(AssembleShader("").empty());
		CHECK(AssembleShader("mov r0, r1").empty());
		CHECK(AssembleShader("vs.2.0").empty());
		for (const char* line : {"move r0, r1", "mov r0", "mov r0, r1, r2", "mov r0,", "mov r0.q, r1",
		                         "mov r0, r1.xyzwx", "mov q0, r1", "mov r, r1", "mov r0, c[a0.x + ]", "mov r0, r1 r2",
		                         "def c0, 1, 2, 3, x", "mov r0., r1", "mov r0, 1-r1_bx2", "nop r0"})
		{
			CAPTURE(line);
			CHECK(AssembleShader(std::string("ps.1.1\n") + line).empty());
		}
	}
}
