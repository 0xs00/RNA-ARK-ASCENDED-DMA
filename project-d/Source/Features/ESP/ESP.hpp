#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <unordered_map>

struct GearPiece
{
    uint8_t     slot = 0;
    int         durability = 0;
    int         maxDurability = 0;
    std::string icon;
};

struct ESPCached
{
    Vector3 worldLoc;
    Vector3 extent;
    float   hp;
    float   maxHp;
    float   torpor;
    float   maxTorpor;
    float   distMeters;
    int32_t team;
    bool    isPlayer;
    bool    isTeam;
    bool    isDead;
    bool    hpOk;
    int     level;
    uint8_t sex;
    bool    isBaby;
    float   babyAge;
    bool    isWild;
    bool    isAlpha;
    bool    isLocal;
    std::string species;
    std::string custom;
    std::string tribe;
    uint8_t aggression = 0xFF;
    uint64_t actor;
    uint64_t root = 0;
    uint64_t key = 0;
    double   created = 0;
    bool     stasised = false;
    uint8_t  carried = 0;
    std::vector<GearPiece> gear;
    std::string held;
    int32_t     ammo = -1;
};

struct StructCached
{
    Vector3     worldLoc;
    float       distMeters;
    int32_t     team;
    bool        isTeam;
    std::string className;
    int         type = 0;

    bool        isContainer = false;
    bool        isTurret    = false;
    bool        canToggle   = false;
    bool        activated   = false;
    bool        needsPower  = false;
    bool        powered     = false;
    int32_t     items       = 0;
    int32_t     maxItems    = 0;
    int32_t     ammo        = 0;
};

using SkelSegments = std::vector<std::pair<Vector3, Vector3>>;

struct SkelEntry
{
    SkelSegments segs;
    bool isLocal = false;
    bool isTeam  = false;
};

struct SkelCamera
{
    double loc[3]{}, rot[3]{};
    float  fov = 0.f;
    bool   ok  = false;
};

struct SkelFrame
{
    std::unordered_map<uint64_t, SkelEntry> skels;
    std::unordered_map<uint64_t, Vector3>   pos;
    SkelCamera cam;
};

struct PosTarget { uint64_t actor = 0, root = 0; };

struct SkelTarget
{
    uint64_t actor = 0, mesh = 0, data = 0;
    float    reach = 0.f;
    bool     isLocal = false, isTeam = false;
    int      misses = 0;
    std::vector<int> bones;
    std::vector<std::pair<int, int>> links;
};

class ESP
{
public:
    void StartBackground();

    void Update(ImDrawList* drawList);

    void SetPreview(std::vector<ESPCached> chars);

    std::shared_ptr<const std::vector<ESPCached>> Snapshot()
    {
        std::lock_guard lk(cacheMx);
        return cache;
    }
    void SetPreviewSkeletons(SkelFrame frame);

    static ESP& Get()
    {
        static ESP instance;
        return instance;
    }

private:
    void BackgroundLoop();
    void SkeletonLoop();

    std::thread                worker;
    std::atomic<bool>          running{false};
    std::mutex                 cacheMx;
    std::shared_ptr<const std::vector<ESPCached>>    cache;
    std::shared_ptr<const std::vector<StructCached>> structCache;
    std::vector<ESPCached>     building;
    std::vector<StructCached>  structBuilding;

    std::thread                skelWorker;
    std::mutex                 skelMx;
    std::vector<SkelTarget>    skelTargets;
    std::vector<PosTarget>     posTargets;
    std::mutex                 skelCacheMx;
    std::shared_ptr<const SkelFrame> skelCache;
};

inline ESP& esp = ESP::Get();

namespace ESPDebug
{
    struct WorkerStats
    {
        uint32_t loop = 0, cands = 0, published = 0;
        uint32_t invalid = 0, dinoTwins = 0, playerTwins = 0, carried = 0, carryBlocked = 0;
        uint64_t localPawn = 0, ownHuman = 0;
        bool     mounted = false, objArrayOk = false;
    };
    WorkerStats Stats();
}
