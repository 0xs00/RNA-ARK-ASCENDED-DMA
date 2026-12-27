#pragma once
#include <array>
#include <string_view>

namespace StructTypes
{
	enum Category : int { Turrets, Storage, Production, Utilities, Base, World, CategoryCount };

	constexpr bool IsStructureCategory(Category c) { return c != World; }

	struct Def
	{
		const char* key;
		const char* label;
		Category    cat;
		const char* match[3];
		bool        on;
		ImVec4      color;
	};

	enum Id : int
	{
		TekTurret, HeavyTurret, AutoTurret, PlantX, TeslaCoil, OtherTurret,
		TekDedi, Vault, LargeStorage, SmallStorage, CryoFridge, Fridge, Transmitter, OtherContainer,
		TekReplicator, Fabricator, Smithy, IndustrialForge, Forge, IndustrialGrill, IndustrialCooker,
		CookingPot, ChemBench, Grinder, MortarPestle, CloningChamber,
		TekGenerator, Generator, TekForcefield, Teleporter, TekBed, Bed, CropPlot, Trough,
		AirConditioner, TrainingDummy, Barrel,
		BearTrap, C4, Foundation, Pillar, Door, Window, Wall, Ceiling, Ramp, Railing, Gate, BeeHive, Vacuum,
		OtherStructure,
		SupplyCrate, ExplorerChest, ExplorerNote, Artifact, Terminal, Nest, ElementNode, ChargeNode,
		GasCollector, BeaverDam, Egg, DroppedItem,
		OilRock, SilicaPearl, BlackPearl, MetalRock, CrystalRock, ObsidianRock, SulfurRock,
		StoneRock, GasVein, SapTap, RareFlower, RareMushroom,
		OtherWorld,
		Count
	};

	inline constexpr Def Defs[Count] = {
		{ "TekTurret",       "Tek Turret",      Turrets,    { "TurretTek" },                         true,  { 0.25f, 0.85f, 1.00f, 1.0f } },
		{ "HeavyTurret",     "Heavy Turret",    Turrets,    { "TurretBaseBP_Heavy", "Turret_Heavy" }, true,  { 1.00f, 0.25f, 0.25f, 1.0f } },
		{ "AutoTurret",      "Auto Turret",     Turrets,    { "TurretBaseBP" },                      true,  { 1.00f, 0.60f, 0.20f, 1.0f } },
		{ "PlantX",          "Plant X",         Turrets,    { "TurretPlant", "PlantSpeciesX" },      false, { 0.40f, 0.90f, 0.30f, 1.0f } },
		{ "TeslaCoil",       "Tesla Coil",      Turrets,    { "Tesla" },                             true,  { 1.00f, 0.90f, 0.20f, 1.0f } },
		{ "OtherTurret",     "Other Turrets",   Turrets,    {},                                      false, { 0.90f, 0.55f, 0.55f, 1.0f } },
		{ "TekDedi",         "Tek Dedi",        Storage,    { "DedicatedStorage" },                  true,  { 0.70f, 0.50f, 1.00f, 1.0f } },
		{ "Vault",           "Vault",           Storage,    { "StorageBox_Huge" },                   true,  { 1.00f, 0.80f, 0.30f, 1.0f } },
		{ "LargeStorage",    "Large Storage",   Storage,    { "StorageBox_Large" },                  false, { 0.85f, 0.70f, 0.50f, 1.0f } },
		{ "SmallStorage",    "Storage Box",     Storage,    { "StorageBox_Small" },                  false, { 0.75f, 0.65f, 0.55f, 1.0f } },
		{ "CryoFridge",      "Cryofridge",      Storage,    { "CryoFridge" },                        true,  { 0.50f, 0.85f, 1.00f, 1.0f } },
		{ "Fridge",          "Refrigerator",    Storage,    { "IceBox", "Fridge" },                  false, { 0.60f, 0.90f, 0.90f, 1.0f } },
		{ "Transmitter",     "Transmitter",     Storage,    { "Transmitter" },                       true,  { 0.40f, 0.70f, 1.00f, 1.0f } },
		{ "OtherContainer",  "Other Containers",Storage,    {},                                      false, { 0.85f, 0.85f, 0.85f, 1.0f } },
		{ "TekReplicator",   "Tek Replicator",  Production, { "Replicator" },                        true,  { 0.95f, 0.60f, 1.00f, 1.0f } },
		{ "Fabricator",      "Fabricator",      Production, { "Fabricator" },                        false, { 0.95f, 0.75f, 0.45f, 1.0f } },
		{ "Smithy",          "Smithy",          Production, { "AnvilBench" },                        false, { 0.80f, 0.70f, 0.60f, 1.0f } },
		{ "IndustrialForge", "Industrial Forge",Production, { "IndustrialForge" },                   false, { 1.00f, 0.55f, 0.30f, 1.0f } },
		{ "Forge",           "Forge",           Production, { "Forge" },                             false, { 0.95f, 0.60f, 0.40f, 1.0f } },
		{ "IndustrialGrill", "Industrial Grill",Production, { "IndustrialGrill" },                   false, { 0.95f, 0.70f, 0.45f, 1.0f } },
		{ "IndustrialCooker","Ind. Cooker",     Production, { "IndustrialCooking" },                 false, { 0.95f, 0.75f, 0.50f, 1.0f } },
		{ "CookingPot",      "Cooking Pot",     Production, { "CookingPot" },                        false, { 0.90f, 0.75f, 0.55f, 1.0f } },
		{ "ChemBench",       "Chemistry Bench", Production, { "ChemBench" },                         false, { 0.60f, 1.00f, 0.70f, 1.0f } },
		{ "Grinder",         "Grinder",         Production, { "Grinder" },                           false, { 0.80f, 0.80f, 0.65f, 1.0f } },
		{ "MortarPestle",    "Mortar & Pestle", Production, { "MortarAndPestle", "Mortar" },         false, { 0.75f, 0.70f, 0.60f, 1.0f } },
		{ "CloningChamber",  "Cloning Chamber", Production, { "CloningChamber" },                    false, { 0.70f, 1.00f, 0.90f, 1.0f } },
		{ "TekGenerator",    "Tek Generator",   Utilities,  { "TekGenerator" },                      true,  { 0.30f, 1.00f, 0.80f, 1.0f } },
		{ "Generator",       "Generator",       Utilities,  { "Generator" },                         true,  { 1.00f, 0.85f, 0.40f, 1.0f } },
		{ "TekForcefield",   "Tek Forcefield",  Utilities,  { "TekShield", "ForceField" },           true,  { 0.50f, 0.80f, 1.00f, 1.0f } },
		{ "Teleporter",      "Teleporters",     Utilities,  { "Teleporter" },                        false, { 0.70f, 0.60f, 1.00f, 1.0f } },
		{ "TekBed",          "Tek Bed",         Utilities,  { "TekBed" },                            false, { 0.40f, 1.00f, 0.80f, 1.0f } },
		{ "Bed",             "Beds",            Utilities,  { "Bed", "SleepingBag" },                false, { 0.60f, 1.00f, 0.60f, 1.0f } },
		{ "CropPlot",        "Crop Plots",      Utilities,  { "CropPlot" },                          false, { 0.55f, 0.85f, 0.35f, 1.0f } },
		{ "Trough",          "Troughs",         Utilities,  { "Trough" },                            false, { 0.80f, 0.90f, 0.50f, 1.0f } },
		{ "AirConditioner",  "Air Conditioner", Utilities,  { "AirConditioner" },                    false, { 0.70f, 0.90f, 1.00f, 1.0f } },
		{ "TrainingDummy",   "Training Dummy",  Utilities,  { "TrainingDummy" },                     false, { 0.80f, 0.80f, 0.80f, 1.0f } },
		{ "Barrel",          "Barrels",         Utilities,  { "Barrel" },                            false, { 0.75f, 0.60f, 0.45f, 1.0f } },
		{ "BearTrap",        "Bear Traps",      Base,       { "BearTrap" },                          true,  { 1.00f, 0.50f, 0.20f, 1.0f } },
		{ "C4",              "C4",              Base,       { "C4" },                                true,  { 1.00f, 0.20f, 0.20f, 1.0f } },
		{ "Foundation",      "Foundations",     Base,       { "Floor_", "Foundation" },              false, { 0.75f, 0.75f, 0.75f, 1.0f } },
		{ "Pillar",          "Pillars",         Base,       { "Pillar" },                            false, { 0.70f, 0.70f, 0.70f, 1.0f } },
		{ "Door",            "Doors & Hatches", Base,       { "Door", "Hatch" },                     false, { 0.80f, 0.65f, 0.50f, 1.0f } },
		{ "Window",          "Windows",         Base,       { "Window" },                            false, { 0.65f, 0.80f, 0.90f, 1.0f } },
		{ "Wall",            "Walls",           Base,       { "Wall" },                              false, { 0.65f, 0.65f, 0.65f, 1.0f } },
		{ "Ceiling",         "Ceilings",        Base,       { "Ceiling", "Roof" },                   false, { 0.60f, 0.60f, 0.60f, 1.0f } },
		{ "Ramp",            "Ramps & Stairs",  Base,       { "Ramp", "Stair", "Ladder" },           false, { 0.70f, 0.65f, 0.60f, 1.0f } },
		{ "Railing",         "Railings",        Base,       { "Railing", "Fence" },                  false, { 0.60f, 0.60f, 0.55f, 1.0f } },
		{ "Gate",            "Gates",           Base,       { "Gate" },                              false, { 0.80f, 0.70f, 0.55f, 1.0f } },
		{ "BeeHive",         "Bee Hives",       Base,       { "BeeHive" },                           false, { 1.00f, 0.85f, 0.20f, 1.0f } },
		{ "Vacuum",          "Vacuum",          Base,       { "Vacuum" },                            false, { 0.60f, 0.80f, 0.90f, 1.0f } },
		{ "OtherStructure",  "Other Structures",Base,       {},                                      false, { 0.55f, 0.55f, 0.55f, 1.0f } },
		{ "SupplyCrate",     "Supply Crates",   World,      { "SupplyCrate" },                       true,  { 1.00f, 0.85f, 0.35f, 1.0f } },
		{ "ExplorerChest",   "Explorer Chests", World,      { "ExplorerChest" },                     true,  { 1.00f, 0.70f, 0.90f, 1.0f } },
		{ "ExplorerNote",    "Explorer Notes",  World,      { "ExplorerNote" },                      false, { 0.90f, 0.90f, 0.60f, 1.0f } },
		{ "Artifact",        "Artifacts",       World,      { "Artifact" },                          true,  { 1.00f, 0.50f, 1.00f, 1.0f } },
		{ "Terminal",        "Terminals",       World,      { "Terminal" },                          true,  { 0.60f, 0.80f, 1.00f, 1.0f } },
		{ "Nest",            "Nests",           World,      { "Nest" },                              false, { 1.00f, 0.70f, 0.40f, 1.0f } },
		{ "ElementNode",     "Element Nodes",   World,      { "ElementNode", "ElementVein" },        true,  { 0.40f, 1.00f, 1.00f, 1.0f } },
		{ "ChargeNode",      "Charge Nodes",    World,      { "ChargeNode", "PowerNode" },           false, { 0.50f, 0.90f, 1.00f, 1.0f } },
		{ "GasCollector",    "Gas Collectors",  World,      { "GasCollector" },                      false, { 0.80f, 1.00f, 0.60f, 1.0f } },
		{ "BeaverDam",       "Beaver Dams",     World,      { "BeaverDam" },                         true,  { 0.80f, 0.60f, 0.40f, 1.0f } },
		{ "Egg",             "Eggs",            World,      { "Egg" },                               false, { 1.00f, 0.95f, 0.70f, 1.0f } },
		{ "DroppedItem",     "Dropped Items",   World,      { "DroppedItem" },                       false, { 0.85f, 0.85f, 0.85f, 1.0f } },
		{ "OilRock",         "Oil Rocks",       World,      { "OilRock", "OilVein", "OilDeposit" },  false, { 0.10f, 0.10f, 0.10f, 1.0f } },
		{ "SilicaPearl",     "Silica Pearls",   World,      { "SilicaPearl" },                        false, { 0.85f, 0.95f, 1.00f, 1.0f } },
		{ "BlackPearl",      "Black Pearls",    World,      { "BlackPearl", "Ambergris" },           false, { 0.30f, 0.20f, 0.50f, 1.0f } },
		{ "MetalRock",       "Metal Rocks",     World,      { "MetalRock", "MetalDeposit", "Metal_Rich" }, false, { 0.70f, 0.75f, 0.80f, 1.0f } },
		{ "CrystalRock",     "Crystal",         World,      { "CrystalRock", "Crystal_Rich", "CrystalDeposit" }, false, { 0.70f, 0.90f, 1.00f, 1.0f } },
		{ "ObsidianRock",    "Obsidian",        World,      { "ObsidianRock", "Obsidian_Rich" },     false, { 0.20f, 0.20f, 0.30f, 1.0f } },
		{ "SulfurRock",      "Sulfur",          World,      { "SulfurRock", "Sulfur_Rich" },         false, { 1.00f, 1.00f, 0.40f, 1.0f } },
		{ "StoneRock",       "Stone Rocks",     World,      { "GenericRock", "StoneRock", "Boulder" }, false, { 0.65f, 0.60f, 0.55f, 1.0f } },
		{ "GasVein",         "Gas Veins",       World,      { "GasVein" },                           false, { 0.80f, 0.60f, 1.00f, 1.0f } },
		{ "SapTap",          "Sap Taps",        World,      { "SapTap", "TreeSap", "SapTree" },      false, { 0.95f, 0.75f, 0.35f, 1.0f } },
		{ "RareFlower",      "Rare Flowers",    World,      { "RareFlower", "WildPlant_RareFlower" }, false, { 1.00f, 0.55f, 0.80f, 1.0f } },
		{ "RareMushroom",    "Rare Mushrooms",  World,      { "RareMushroom", "WildPlant_RareMushroom" }, false, { 0.85f, 0.60f, 0.45f, 1.0f } },
		{ "OtherWorld",      "Other World",     World,      {},                                      false, { 0.50f, 0.50f, 0.50f, 1.0f } },
	};

	constexpr bool TableMatchesEnum()
	{
		for (int i = 0; i < Count; ++i)
			if (!Defs[i].key || !Defs[i].label) return false;
		return std::string_view(Defs[OtherTurret].key) == "OtherTurret" &&
		       std::string_view(Defs[OtherContainer].key) == "OtherContainer" &&
		       std::string_view(Defs[CloningChamber].key) == "CloningChamber" &&
		       std::string_view(Defs[Barrel].key) == "Barrel" &&
		       std::string_view(Defs[OtherStructure].key) == "OtherStructure" &&
		       std::string_view(Defs[OilRock].key) == "OilRock" &&
		       std::string_view(Defs[RareMushroom].key) == "RareMushroom" &&
		       std::string_view(Defs[OtherWorld].key) == "OtherWorld";
	}
	static_assert(TableMatchesEnum(), "StructTypes::Defs out of step with StructTypes::Id");

	inline int Classify(std::string_view cls, bool container, bool turret, bool owned)
	{
		for (int i = 0; i < Count; ++i)
		{
			if (Defs[i].cat == Base && !owned) continue;
			for (const char* m : Defs[i].match)
				if (m && cls.find(m) != std::string_view::npos)
					return i;
		}
		if (turret || cls.find("Turret") != std::string_view::npos) return OtherTurret;
		if (container) return OtherContainer;
		return owned ? OtherStructure : OtherWorld;
	}

	struct Setting { bool Enabled; ImVec4 Color; };
	using Settings = std::array<Setting, Count>;

	inline Settings DefaultSettings()
	{
		Settings s{};
		for (int i = 0; i < Count; ++i) s[i] = { Defs[i].on, Defs[i].color };
		return s;
	}
}
