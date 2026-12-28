// Copyright PoFig Games Studio. All Rights Reserved.

using UnrealBuildTool;

public class ModularOnlineDeveloper : ModuleRules
{
	public ModularOnlineDeveloper(ReadOnlyTargetRules target) : base(target)
	{
		ModularOnlineDefaults.Apply(this);

		PrivateDependencyModuleNames.AddRange(
			[
				"Core",
				"CoreOnline",
				"CoreUObject",
				"Engine",
				"GameplayTags",
				"ModularOnline",
				"OnlineServicesCommon",
				"OnlineServicesInterface",
				// IPluginManager, which is where the tests find the plugin's own translations.
				"Projects",
			]
		);

		// Iris, for the descriptor builder the account id test uses.
		SetupIrisSupport(target);
	}
}
