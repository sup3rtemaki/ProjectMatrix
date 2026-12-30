#define SDL_MAIN_HANDLED
#include "cycle.h"

#include <cassert>
#include <cmath>
#include <iostream>

#ifdef _WIN32
#include <crtdbg.h>
#endif

namespace {
bool close(float a, float b, float tolerance = 0.01f) {
	return std::abs(a - b) < tolerance;
}

void testMovement() {
	Cycle cycle({ 0, 0, 0, 255 }, { 0, 0, 0, 255 }, nullptr, 8);
	cycle.reset({ 30, 30 }, Direction::East);
	const Vec2 initial = cycle.center();
	cycle.steer(0.0f, 1.0f, 10.0f);
	assert(close(cycle.speed(), Cycle::MAX_SPEED));
	cycle.steer(0.0f, -1.0f, 10.0f);
	assert(close(cycle.speed(), Cycle::MIN_SPEED));
	cycle.steer(0.0f, 0.0f, 1.0f);
	assert(close(cycle.speed(), Cycle::MIN_SPEED));

	for (int i = 0; i < 10; ++i) {
		cycle.steer(1.0f, 0.0f, 0.025f);
		cycle.advance(cycle.speed() * 0.025f);
	}
	assert(close(cycle.headingDegrees(), 45.0f));
	assert(cycle.center().x > initial.x && cycle.center().y > initial.y);
	assert(cycle.trail().getSegments(&cycle).size() > 1);
	cycle.steer(-1.0f, 0.0f, 0.25f);
	assert(close(cycle.headingDegrees(), 0.0f));
	cycle.respawn({ 30, 30 }, Direction::North);
	assert(close(cycle.speed(), Cycle::BASE_SPEED));
	assert(close(cycle.headingDegrees(), 270.0f));
}

void testRotatedCollisions() {
	const float radians = 3.14159265358979323846f / 4.0f;
	const OrientedBox bike = geom::orientedBox({ -10, -1, 20, 2 }, { 0, 0 }, radians);
	const OrientedBox wall = geom::orientedBox({ 5, 5, 2, 2 }, { 0, 0 }, 0.0f);
	const OrientedBox emptyCorner = geom::orientedBox({ -7, 5, 1, 1 }, { 0, 0 }, 0.0f);
	assert(geom::sweptBoxIntersectsBox(bike, { 0, 0 }, wall));
	assert(!geom::sweptBoxIntersectsBox(bike, { 0, 0 }, emptyCorner));
	assert(geom::sweptBoxIntersectsSegment(bike, { 0, 0 }, { 0, -2 }, { 0, 2 }));
	assert(!geom::sweptBoxIntersectsSegment(bike, { 0, 0 }, { -7, 5 }, { -6, 6 }));

	const OrientedBox small = geom::orientedBox({ -1, -1, 2, 2 }, { 0, 0 }, 0.0f);
	const OrientedBox target = geom::orientedBox({ 4, -1, 1, 2 }, { 0, 0 }, 0.0f);
	assert(geom::sweptBoxIntersectsBox(small, { 8, 0 }, target));
	assert(!geom::sweptBoxIntersectsBox(small, { 0, 8 }, target));
	assert(geom::sweptBoxIntersectsSegment(small, { 8, 0 }, { 4, -2 }, { 4, 2 }));
	assert(!geom::sweptBoxIntersectsSegment(small, { 0, 8 }, { 4, -2 }, { 4, 2 }));
	assert(geom::boxInsideRect(small, { -2, -2, 4, 4 }));
	assert(!geom::boxInsideRect(bike, { -5, -5, 10, 10 }));
}

void testSelfTrailPrecision() {
	assert(!geom::intersectSegments({ 3145.490967f, 324.9720154f }, { 3147.487305f, 325.0941162f },
		{ 2868.0f, 308.0f }, { 3119.539551f, 323.3847656f }));

	Cycle cycle({ 0, 0, 0, 255 }, { 255, 255, 255, 255 }, nullptr, 8);
	cycle.reset({ 358, 38 }, Direction::East);
	cycle.steer(1.0f, 0.0f, 3.5f / Cycle::TURN_SPEED);
	cycle.steer(0.0f, 0.0f, 0.01f);
	for (int i = 0; i < 250; ++i) {
		const Vec2 before = cycle.center();
		cycle.advance(2.0f);
		for (const LineSegment& segment : cycle.trail().getSegments(&cycle, true, 28.0f)) {
			assert(!geom::intersectSegments(before, cycle.center(), segment.a, segment.b));
		}
	}

	float alongMovement = -1.0f;
	Vec2 hit;
	assert(geom::intersectSegments({ 100.0f, 100.0f }, { 104.0f, 100.0f },
		{ 102.0f, 90.0f }, { 102.0f, 110.0f }, &hit, &alongMovement));
	assert(close(hit.x, 102.0f) && close(hit.y, 100.0f) && close(alongMovement, 0.5f));
	assert(geom::intersectSegments({ 3000.0f, 300.0f }, { 3004.0f, 300.0f },
		{ 2990.0f, 299.999f }, { 3010.0f, 300.001f }));
}

}

int main() {
#ifdef _WIN32
	_set_error_mode(_OUT_TO_STDERR);
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
	testMovement();
	testRotatedCollisions();
	testSelfTrailPrecision();
	std::cout << "Movement and rotated collision tests passed\n";
}
