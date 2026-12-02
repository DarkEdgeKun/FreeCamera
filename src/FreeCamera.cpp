#include "Global.h"
#include <unordered_map>
#include "Entry.h"
#include "gmlib/mc/network/BinaryStream.h"
#include "gmlib/mc/world/actor/Player.h"
#include "ll/api/memory/Hook.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/network/packet/AddPlayerPacket.h"
#include "mc/network/packet/RemoveActorPacket.h"
#include "mc/network/packet/PlayerSkinPacket.h"
#include "mc/network/packet/UpdateAbilitiesPacket.h"
#include "mc/server/ServerPlayer.h"
#include "mc/world/actor/ActorDamageSource.h"
#include "mc/world/actor/ActorHurtResult.h"
#include "mc/world/actor/HurtParameters.h"
#include "mc/world/actor/player/SerializedSkinRef.h"

std::unordered_set<uint64> FreeCamList;
namespace FreeCamera {
std::unordered_map<uint64, ::GameType> SavedGameModes;
bool                                   g_enabling = false;
}

namespace FreeCamera {

void EnableFreeCameraPacket(Player* pl) {
    ((gmlib::GMPlayer*)pl)->setClientGamemode(GameType::Spectator);
}

void SendFakePlayerPacket(Player* pl) {
    // Client Player
    AddPlayerPacket pkt1(*pl);
    pkt1.mRuntimeId = ActorRuntimeID(pkt1.mRuntimeId->rawID + 114514);
    auto randomUuid = mce::UUID::random();
    pkt1.mUuid      = randomUuid;
    pl->sendNetworkPacket(pkt1);
    // Update Skin
    // 26.60 的 PlayerSkinPacketPayload 只有 mUUID / mSkin / 两个 LocalizedSkinName 四个字段，
    // 旧代码手工写包时多写了 writeString("") x2 + writeBool(true)，客户端解析错位 → BadPacket-90 断线。
    // 这里改用原版 PlayerSkinPacket，序列化交给 bedrock_runtime，不再手写字节。
    auto skin = pl->mSkin.get();
    if (!skin) return;
    if (!Entry::getInstance().getConfig().sendSkinPacket) { return; }
    PlayerSkinPacket pkt2;
    pkt2.mUUID                = randomUuid;
    pkt2.mSkin                = *skin;
    pkt2.mLocalizedNewSkinName = "";
    pkt2.mLocalizedOldSkinName = "";
    pkt2.sendTo(*pl);
}

void DisableFreeCameraPacket(Player* pl) {
    ((gmlib::GMPlayer*)pl)->setClientGamemode(pl->getPlayerGameType());
    auto uniqueId  = pl->getOrCreateUniqueID();
    uniqueId.rawID = uniqueId.rawID + 114514;
    // RemoveActorPacket(uniqueId).sendTo(*pl);
    auto pkt      = RemoveActorPacket();
    pkt.mEntityId = uniqueId;
    pkt.sendTo(*pl);
    UpdateAbilitiesPacket(pl->getOrCreateUniqueID(), pl->getAbilities()).sendTo(*pl);
}

/*
void SendActorLinkPacket(Player* pl) {
    auto links = pl->getLinks();
    for (auto& link : links) {
        GMLIB_BinaryStream bs;
        if (ll::service::getLevel()->getPlayer(link.A)) {
            bs.writeVarInt64(link.A.id + 114514);
        } else {
            bs.writeVarInt64(link.A.id);
        }
        if (ll::service::getLevel()->getPlayer(link.B)) {
            bs.writeVarInt64(link.B.id + 114514);
        } else {
            bs.writeVarInt64(link.B.id);
        }
        bs.writeUnsignedChar((uchar)link.type);
        bs.writeBool(link.mImmediate);
        bs.writeBool(link.mPassengerInitiated);
        GMLIB::Server::NetworkPacket<(int)MinecraftPacketIds::SetActorLink> pkt(bs.getAndReleaseData());
        pl->sendNetworkPacket(pkt);
    }
}
*/

void EnableFreeCamera(Player* pl) {
    auto& cfg  = Entry::getInstance().getConfig();
    auto  guid = pl->getNetworkIdentifier().mGuid.g;
    FreeCamList.insert(guid);
    if (cfg.debug) {
        auto pos = pl->getPosition();
        pl->sendMessage(
            "§e[FC] pos=" + std::to_string((int)pos.x) + "," + std::to_string((int)pos.y) + ","
            + std::to_string((int)pos.z) + " dim=" + std::to_string((int)pl->getDimensionId()) + " gm="
            + std::to_string((int)pl->getPlayerGameType()) + " hp=" + std::to_string((int)pl->getHealth())
            + " rtid=" + std::to_string((unsigned long long)pl->getRuntimeID().rawID)
        );
    }
    if (cfg.useServerSpectator) {
        // 服务端真旁观者：客户端自己就能自由飞行、区块由服务端正常加载
        SavedGameModes[guid] = pl->getPlayerGameType();
        g_enabling           = true;
        ((ServerPlayer*)pl)->setPlayerGameType(GameType::Spectator);
        g_enabling = false;
    } else {
        EnableFreeCameraPacket(pl);
    }
    if (cfg.sendFakePlayerPacket) { SendFakePlayerPacket(pl); }
    // SendActorLinkPacket(pl);
}

void DisableFreeCamera(Player* pl) {
    auto pos   = pl->getFeetPos();
    auto dimid = pl->getDimensionId();
    auto guid  = pl->getNetworkIdentifier().mGuid.g;
    // auto links = pl->getLinks();
    FreeCamList.erase(guid);
    if (Entry::getInstance().getConfig().useServerSpectator) {
        auto it = SavedGameModes.find(guid);
        g_enabling = true;
        ((ServerPlayer*)pl)->setPlayerGameType(it != SavedGameModes.end() ? it->second : GameType::Survival);
        g_enabling = false;
        if (it != SavedGameModes.end()) { SavedGameModes.erase(it); }
    } else {
        DisableFreeCameraPacket(pl);
    }
    pl->teleport(pos, dimid);
    // for (auto& link : links) {
    //     auto ride  = ll::service::getLevel()->fetchEntity(link.A);
    //     auto rider = ll::service::getLevel()->fetchEntity(link.B);
    //     if (ride && rider) {
    //        rider->startRiding(*ride);
    //    }
    //}
}

LL_TYPE_INSTANCE_HOOK(
    ServerPlayerMoveHandleEvent,
    ll::memory::HookPriority::Normal,
    ServerNetworkHandler,
    &ServerNetworkHandler::$handle,
    void,
    NetworkIdentifier const&     id,
    PlayerAuthInputPacket const& pkt
) {
    if (FreeCamList.contains(id.mGuid.g) && Entry::getInstance().getConfig().freezeMovement) {
        return;
    } else {
        return origin(id, pkt);
    }
}

LL_TYPE_INSTANCE_HOOK(
    PlayerGamemodeChangeEvent,
    ll::memory::HookPriority::Normal,
    ServerPlayer,
    &ServerPlayer::$setPlayerGameType,
    void,
    ::GameType gamemode
) {
    origin(gamemode);
    if (!g_enabling && FreeCamList.contains(getNetworkIdentifier().mGuid.g)) {
        DisableFreeCamera(this);
    }
}

LL_TYPE_INSTANCE_HOOK(
    PlayerHurtEvent,
    ll::memory::HookPriority::Normal,
    Player,
    &Player::$_hurt,
    ::ActorHurtResult,
    ::ActorDamageSource const& source,
    float                      damage,
    ::HurtParameters const&    hurtParameters
) {
    if ((this->isSurvival() || this->isAdventure()) && FreeCamList.contains(this->getNetworkIdentifier().mGuid.g)) {
        DisableFreeCamera(this);
    }
    return origin(source, damage, hurtParameters);
}

LL_TYPE_INSTANCE_HOOK(
    PlayerDieEvent,
    ll::memory::HookPriority::Normal,
    Player,
    &Player::$die,
    void,
    class ActorDamageSource const& a1
) {
    if (FreeCamList.contains(getNetworkIdentifier().mGuid.g)) {
        DisableFreeCamera(this);
    }
    return origin(a1);
}

LL_TYPE_INSTANCE_HOOK(
    PlayerLeftEvent,
    ll::memory::HookPriority::Normal,
    ServerPlayer,
    &ServerPlayer::disconnect,
    void
) {
    FreeCamList.erase(getNetworkIdentifier().mGuid.g);
    return origin();
}

struct Impl {
    ll::memory::HookRegistrar<
        ServerPlayerMoveHandleEvent,
        PlayerGamemodeChangeEvent,
        PlayerHurtEvent,
        PlayerDieEvent,
        PlayerLeftEvent>
        r;
};

std::unique_ptr<Impl> impl;

void freecameraHook(bool enable) {
    if (enable) {
        if (!impl) impl = std::make_unique<Impl>();
    } else {
        impl.reset();
    }
};

} // namespace FreeCamera