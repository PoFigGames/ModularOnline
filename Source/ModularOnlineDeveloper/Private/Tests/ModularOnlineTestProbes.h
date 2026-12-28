// Copyright PoFig Games Studio. All Rights Reserved.

#pragma once

#include "GameFramework/OnlineReplStructs.h"

#include "ModularOnlineTestProbes.generated.h"


/**
 * @struct FModularAccountIdProbe
 *
 * @brief An account id held the way APlayerState::UniqueId holds one, so a test can ask Iris how it replicates.
 */
USTRUCT()
struct FModularAccountIdProbe
{
	GENERATED_BODY()

	UPROPERTY()
	FUniqueNetIdRepl Id { };
};
