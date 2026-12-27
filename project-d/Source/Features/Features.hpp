#include <SDK.hpp>

#include <Aimbot/Aimbot.hpp>
#include <ESP/ESP.hpp>
#include <Misc/LongArms.hpp>
#include <Misc/InfiniteWeight.hpp>
#include <Misc/MountMods.hpp>
#include <Misc/ShowFlags.hpp>
#include <Misc/Ghost.hpp>
#include <Misc/WeaponMods.hpp>

class Features
{
public:

	void InitAimbot()
	{
		thread([&]()
		{
			while (Globals::Running)
			{
				this_thread::sleep_for(chrono::milliseconds(1));

				aim.Update();
			}
		}).detach();
	}

	static Features& Get()
	{
		static Features instance;
		return instance;
	}

	bool Init()
	{
		esp.StartBackground();
		thread(LongArms::Loop).detach();
		thread(InfiniteWeight::Loop).detach();
		thread(MountMods::Loop).detach();
		thread(ShowFlags::Loop).detach();
		thread(Ghost::Loop).detach();
		thread(WeaponMods::Loop).detach();
		return true;
	}
};

inline Features& features = Features::Get();