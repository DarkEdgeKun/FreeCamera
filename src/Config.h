#pragma once
#include <string>

namespace FreeCamera {

struct Config {
    int version = 2;

    std::string language = "zh_CN";

    /// 是否发送假玩家实体包（AddPlayerPacket）
    bool sendFakePlayerPacket = true;
    /// 是否给假玩家发皮肤包（PlayerSkinPacket）
    bool sendSkinPacket = true;
    /// 是否吞掉玩家移动包（服务端冻结位置，客户端自由飞）
    bool freezeMovement = true;
    /// 用"服务端真旁观者"模式（推荐）：服务端把玩家设为 spectator，
    /// 客户端正常自由飞行、区块正常加载，不会再出现白色虚空。
    /// false = 旧 hack（只切客户端模式 + 冻结移动），在 26.60 上会导致虚空/崩溃。
    bool useServerSpectator = true;
    /// 详细日志：把包字段打到玩家聊天栏
    bool debug = false;
};

} // namespace FreeCamera
