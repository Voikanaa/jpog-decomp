#include "game/AVisitorInterface.h"

#include "game/ParkState.h"

int AVisitorInterface::sm_aiCrowdChannels[4] = {-1, -1, -1, -1};

void AVisitorInterface::LeaveInGameState()
{
	for (int& channel : sm_aiCrowdChannels)
	{
		if (channel != -1)
		{
			jpog::StopSound(channel);
			channel = -1;
		}
	}
}
