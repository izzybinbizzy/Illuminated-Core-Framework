// Illuminated Core Framework: each folding mod's drafted module file and MMSF manifest, byte for byte.
// Copyright (C) 2026 izzydoingit
// GPL-3.0-or-later; see the LICENSE file.
//
// Written by `make core manifests.py` in the same run that writes the drafts (core revival 2026-12-07\mods for the core\);
// never edited by hand. testcore's Drafted() reads them through the Core's own readers.

#pragma once

#include <array>
#include <string_view>

namespace DraftedManifests
{
	struct Draft
	{
		std::string_view folder;
		std::string_view part;
		std::string_view title;
		std::string_view mmsf;
		std::string_view version;
		std::string_view moduleText;
		std::string_view manifestText;
	};

	inline constexpr std::array<Draft, 5> kDrafts{ {
		{ "Illuminated", "illuminated", "Illuminated - Spell Lighting NG", "IlluminatedSpellLightingNG", "4.0.0",
			R"json({
  "format": 2,
  "module": "illuminated",
  "title": "Illuminated - Spell Lighting NG",
  "mmsf": "IlluminatedSpellLightingNG"
}
)json",
			R"json({
  "MMSFManifest": true,
  "id": "IlluminatedSpellLightingNG",
  "version": "4.0.0",
  "detailedLogging": false,
  "notifications": true,
  "compatibility": [
    {
      "id": "IlluminatedCoreFramework",
      "minimumVersion": "1.0.0",
      "maximumVersion": "1.99.99",
      "Required": true,
      "notification": "Illuminated - Spell Lighting NG 4.0 needs Illuminated Core Framework 1.0.0 or newer."
    }
  ]
}
)json" },
		{ "RELight", "relight", "RELight - Spell Lighting NG", "RELightSpellLightingNG", "5.0.0",
			R"json({
  "format": 2,
  "module": "relight",
  "title": "RELight - Spell Lighting NG",
  "mmsf": "RELightSpellLightingNG"
}
)json",
			R"json({
  "MMSFManifest": true,
  "id": "RELightSpellLightingNG",
  "version": "5.0.0",
  "detailedLogging": false,
  "notifications": true,
  "compatibility": [
    {
      "id": "IlluminatedCoreFramework",
      "minimumVersion": "1.0.0",
      "maximumVersion": "1.99.99",
      "Required": true,
      "notification": "RELight - Spell Lighting NG 5.0 needs Illuminated Core Framework 1.0.0 or newer."
    }
  ]
}
)json" },
		{ "Dynamic Wards", "dynamicwards", "Dynamic Wards", "DynamicWards", "5.0.0",
			R"json({
  "format": 2,
  "module": "dynamicwards",
  "title": "Dynamic Wards",
  "mmsf": "DynamicWards"
}
)json",
			R"json({
  "MMSFManifest": true,
  "id": "DynamicWards",
  "version": "5.0.0",
  "detailedLogging": false,
  "notifications": true,
  "compatibility": [
    {
      "id": "IlluminatedCoreFramework",
      "minimumVersion": "1.0.0",
      "maximumVersion": "1.99.99",
      "Required": true,
      "notification": "Dynamic Wards 5.0 needs Illuminated Core Framework 1.0.0 or newer."
    }
  ]
}
)json" },
		{ "Creatures", "creatures", "Illuminated - Creature Lighting NG", "IlluminatedCreatureLightingNG", "2.0.0",
			R"json({
  "format": 2,
  "module": "creatures",
  "title": "Illuminated - Creature Lighting NG",
  "mmsf": "IlluminatedCreatureLightingNG"
}
)json",
			R"json({
  "MMSFManifest": true,
  "id": "IlluminatedCreatureLightingNG",
  "version": "2.0.0",
  "detailedLogging": false,
  "notifications": true,
  "compatibility": [
    {
      "id": "IlluminatedCoreFramework",
      "minimumVersion": "1.0.0",
      "maximumVersion": "1.99.99",
      "Required": true,
      "notification": "Illuminated - Creature Lighting NG 2.0 needs Illuminated Core Framework 1.0.0 or newer."
    }
  ]
}
)json" },
		{ "Soul Gem Hub", "soulgemhub", "Illuminated - Soul Gem Hub", "IlluminatedSoulGemHub", "2.0.0",
			R"json({
  "format": 2,
  "module": "soulgemhub",
  "title": "Illuminated - Soul Gem Hub",
  "mmsf": "IlluminatedSoulGemHub"
}
)json",
			R"json({
  "MMSFManifest": true,
  "id": "IlluminatedSoulGemHub",
  "version": "2.0.0",
  "detailedLogging": false,
  "notifications": true,
  "compatibility": [
    {
      "id": "IlluminatedCoreFramework",
      "minimumVersion": "1.0.0",
      "maximumVersion": "1.99.99",
      "Required": true,
      "notification": "Illuminated - Soul Gem Hub 2.0 needs Illuminated Core Framework 1.0.0 or newer."
    }
  ]
}
)json" },
	} };
}
