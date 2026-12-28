// Copyright PoFig Games Studio. All Rights Reserved.

#pragma once

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

namespace PoFigGames::Online::Tests
{
	/** Where every test of this plugin runs. */
	inline constexpr EAutomationTestFlags TestFlags
	{
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter
	};
}

#endif
