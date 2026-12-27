#pragma once
#include "Memory/Memory.h"


namespace ASA::PatternScan
{
	inline uint64_t ResolveRelative(uint64_t addr, int offset_to_disp, int total_inst_size)
	{
		if (!addr) return 0;
		for (int i = 0; i < 8; ++i)
		{
			const int32_t disp = mem.Read<int32_t>(addr + offset_to_disp);
			if (disp) return addr + total_inst_size + static_cast<int64_t>(disp);
			Sleep(10);
		}
		return 0;
	}

	inline bool LooksLikeObjArray(uint64_t g)
	{
		if (!g) return false;
		auto heap = [](uint64_t p) { return p > 0x10000 && (p >> 47) == 0; };
		const uint64_t objs = mem.Read<uint64_t>(g + Offsets::GObjectArray::Objects);
		const int32_t  num  = mem.Read<int32_t>(g + Offsets::GObjectArray::NumElements);
		if (!heap(objs) || num < 1000 || num > 0x4000000) return false;
		const uint64_t chunk0 = mem.Read<uint64_t>(objs);
		if (!heap(chunk0)) return false;
		return heap(mem.Read<uint64_t>(chunk0 + Offsets::FUObjectItem::Object));
	}

	inline uint64_t FindGWorld()
	{
		const uint64_t base = Globals::ClientBase;
		const uint64_t size = 0x12000000;
		const char* sig = "48 8B 05 ? ? ? ? 48 8B 88 00 03 00 00";
		uint64_t hit = mem.FindSignature(sig, base, base + size);
		if (!hit)
		{
			LOG_WARN("GWorld primary sig missed; trying fallback");
			const char* sig2 = "48 8B 05 ? ? ? ? 48 85 C0 74 ? 48 8B 40";
			hit = mem.FindSignature(sig2, base, base + size);
			if (!hit) { LOG_ERROR("GWorld not found"); return 0; }
		}
		return ResolveRelative(hit, 3, 7);
	}

	inline uint64_t FindGObjects()
	{
		const uint64_t base = Globals::ClientBase;
		const uint64_t size = 0x12000000;
		const char* sig = "48 8B 05 ? ? ? ? 48 8B 0C C8 48 8D 04 D1";
		uint64_t hit = mem.FindSignature(sig, base, base + size);
		if (!hit) return 0;
		for (int i = 0; i < 5; ++i)
		{
			const uint64_t g = ResolveRelative(hit, 3, 7);
			if (LooksLikeObjArray(g)) return g;
			Sleep(20);
		}
		LOG_ERROR("GObjects resolved but failed validation");
		return 0;
	}

	inline uint64_t FindGNames()
	{
		const uint64_t base = Globals::ClientBase;
		const uint64_t size = 0x12000000;
		const char* sig = "48 8D 05 ? ? ? ? EB 13 48 8D 0D ? ? ? ? E8 ? ? ? ? C6 05";
		uint64_t hit = mem.FindSignature(sig, base, base + size);
		if (!hit) return 0;
		return ResolveRelative(hit, 3, 7);
	}

	inline uint64_t FindProcessEvent()
	{
		const uint64_t base = Globals::ClientBase;
		const uint64_t size = 0x12000000;
		const char* sig = "40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC 00 01 00 00 48 8D 6C 24 30 48 89 9D";
		return mem.FindSignature(sig, base, base + size);
	}

	inline uint64_t FindAppendString()
	{
		const uint64_t base = Globals::ClientBase;
		const uint64_t size = 0x12000000;
		const char* sig = "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 8B DA 48 8B F9 E8";
		return mem.FindSignature(sig, base, base + size);
	}

	inline bool Initialize()
	{
		LOG_INFO("Scanning ArkAscended.exe for UE5 globals...");

		Globals::GWorld       = FindGWorld();
		Globals::GNames       = FindGNames();
		Globals::GObjects     = FindGObjects();
		Globals::ProcessEvent = FindProcessEvent();
		Globals::AppendString = FindAppendString();

		auto rva = [](uint64_t a) { return a ? (a - Globals::ClientBase) : 0; };
		LOG_INFO("  GWorld       = 0x{:X} (RVA 0x{:X})", Globals::GWorld,       rva(Globals::GWorld));
		LOG_INFO("  GNames       = 0x{:X} (RVA 0x{:X})", Globals::GNames,       rva(Globals::GNames));
		LOG_INFO("  GObjects     = 0x{:X} (RVA 0x{:X})", Globals::GObjects,     rva(Globals::GObjects));
		LOG_INFO("  ProcessEvent = 0x{:X} (RVA 0x{:X})", Globals::ProcessEvent, rva(Globals::ProcessEvent));
		LOG_INFO("  AppendString = 0x{:X} (RVA 0x{:X})", Globals::AppendString, rva(Globals::AppendString));

		return Globals::GWorld != 0;
	}
}
