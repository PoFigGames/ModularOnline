// Copyright PoFig Games Studio. All Rights Reserved.

#pragma once

#include "Internationalization/Text.h"
#include "UObject/NameTypes.h"

namespace PoFigGames::Online
{
	/** The plugin's string table asset; every sentence it shows a player is read from here. */
	inline const FName StringTableId { TEXT("/ModularOnline/StringTables/ModularOnline.ModularOnline") };
}

/**
 * A sentence from the plugin's string table, loaded before it is returned. The engine's default policy loads the table asynchronously
 * while anything else is streaming, and text formatted or drawn before it arrives keeps the missing entry placeholder (checked on
 * 2026-12-18 against UE 5.9).
 */
#define MODULARONLINELOCTABLE(KEY) \
FText::FromStringTable(PoFigGames::Online::StringTableId, TEXT(KEY), EStringTableLoadingPolicy::FindOrFullyLoad)
