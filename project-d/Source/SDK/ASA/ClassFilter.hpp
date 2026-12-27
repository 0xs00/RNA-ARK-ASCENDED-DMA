#pragma once
#include <atomic>
#include <mutex>
#include <unordered_map>
#include "Offsets.hpp"
#include "Memory/Memory.h"

namespace ASA::ClassFilter
{
	enum class Kind : uint8_t { Other = 0, Player, Dino, PrimalOther };

	struct ChainInfo
	{
		uint64_t ptrs[24]{};
		int32_t  sizes[24]{};
		int      depth = 0;
	};

	inline ChainInfo ReadChain(uint64_t cls)
	{
		ChainInfo info;
		uint64_t c = cls;
		while (c && info.depth < 24)
		{
			uint8_t hdr[0x60]{};
			if (!mem.Read(c, hdr, sizeof(hdr))) break;
			info.ptrs[info.depth]  = c;
			info.sizes[info.depth] = *reinterpret_cast<int32_t*>(hdr + Offsets::UStruct::Size);
			info.depth++;
			uint64_t super = *reinterpret_cast<uint64_t*>(hdr + Offsets::UStruct::SuperStruct);
			if (super == c) break;
			c = super;
		}
		return info;
	}

	inline bool LooksLikeDinoChain(uint64_t cls)
	{
		if (!cls) return false;
		const ChainInfo info = ReadChain(cls);
		for (int i = 1; i < info.depth; ++i)
			if (info.sizes[i] == 0x18D8) return info.sizes[i - 1] > 0x2A00;
		return false;
	}

	constexpr int kPrimalFromRoot  = 7;
	constexpr int kShooterFromRoot = 8;

	inline std::atomic<uint64_t> primalCharClass{0};
	inline std::atomic<uint64_t> shooterClass{0};

	inline std::atomic<uint64_t> containerClass{0};
	inline std::atomic<uint64_t> turretClass{0};

	enum StructFlags : uint8_t { SF_None = 0, SF_Container = 1, SF_Turret = 2 };

	struct Entry { Kind kind; uint8_t sflags; };

	inline std::mutex                          cacheMx;
	inline std::unordered_map<uint64_t, Entry> cache;

	inline void Reset()
	{
		primalCharClass = 0;
		shooterClass = 0;
		std::lock_guard lk(cacheMx);
		cache.clear();
	}

	inline bool Learned() { return primalCharClass != 0 && shooterClass != 0; }

	inline bool Learn(uint64_t localPawnClass)
	{
		if (Learned()) return true;
		ChainInfo info = ReadChain(localPawnClass);
		if (info.depth < kShooterFromRoot) return false;
		const int primalIdx = info.depth - kPrimalFromRoot;
		if (info.sizes[primalIdx] <= info.sizes[primalIdx + 1]) return false;
		const int shooterIdx = info.depth - kShooterFromRoot;
		if (info.sizes[shooterIdx] >= 0x2A20) return false;
		primalCharClass = info.ptrs[primalIdx];
		shooterClass    = info.ptrs[shooterIdx];
		return true;
	}

	inline Kind FromChain(const ChainInfo& info)
	{
		const uint64_t primal = primalCharClass, shooter = shooterClass;
		if (!primal) return Kind::Other;
		for (int i = 0; i < info.depth; ++i)
		{
			if (info.ptrs[i] != primal) continue;
			if (i == 0) return Kind::PrimalOther;
			return info.ptrs[i - 1] == shooter ? Kind::Player : Kind::Dino;
		}
		return Kind::Other;
	}

	inline uint8_t StructFlagsFromChain(const ChainInfo& info)
	{
		const uint64_t cont = containerClass, tur = turretClass;
		uint8_t f = SF_None;
		for (int i = 0; i < info.depth; ++i)
		{
			if (cont && info.ptrs[i] == cont) f |= SF_Container;
			if (tur  && info.ptrs[i] == tur)  f |= SF_Turret | SF_Container;
		}
		return f;
	}

	inline Entry Lookup(uint64_t cls)
	{
		if (!cls || !Learned()) return { Kind::Other, SF_None };
		{
			std::lock_guard lk(cacheMx);
			if (auto it = cache.find(cls); it != cache.end()) return it->second;
		}
		const ChainInfo info = ReadChain(cls);
		Entry e{ FromChain(info), StructFlagsFromChain(info) };
		std::lock_guard lk(cacheMx);
		cache[cls] = e;
		return e;
	}

	inline Kind Classify(uint64_t cls) { return Lookup(cls).kind; }
}
