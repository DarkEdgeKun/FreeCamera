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
    /// 详细日志：把包字段打到玩家聊天栏
    bool debug = false;
};

} // namespace FreeCamera
