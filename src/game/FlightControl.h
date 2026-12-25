#pragma once

class AHelicopterSteer;

namespace jpog
{

struct FlightControl
{
	// Steers a helicopter or a balloon to its waypoint, above the terrain if that is far away. Returns how far it is on
	// the map.
	static float FlyToWaypoint(AHelicopterSteer& steer);
};

} // namespace jpog
