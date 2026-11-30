#pragma once
// GENERATED from the AI Hub layout script (tile coordinates -> world pixels). Do not hand-edit; regenerate.
#include <vector>
#include <string>

namespace Demo { namespace AIHubLayout {
	// Arrival points: two tiles off the trigger they come from, so a portal never re-fires.
	constexpr float FROM_ALLEY_X = 1208.0f, FROM_ALLEY_Y = 2440.0f;
	constexpr float FROM_BOSS_X = 1208.0f, FROM_BOSS_Y = 232.0f;
	constexpr float FROM_ARCHIVE_W_X = 936.0f, FROM_ARCHIVE_W_Y = 1144.0f;
	constexpr float FROM_ARCHIVE_E_X = 1464.0f, FROM_ARCHIVE_E_Y = 1144.0f;
	constexpr float INTO_ARCHIVE_X = 1272.0f, INTO_ARCHIVE_Y = 2856.0f;
	// Where the Context Gate's three sockets are, in world pixels (gate sprite at tile 68,4).
	constexpr float SOCKET0_X = 1160.0f, SOCKET0_Y = 132.0f;
	constexpr float SOCKET1_X = 1200.0f, SOCKET1_Y = 132.0f;
	constexpr float SOCKET2_X = 1238.0f, SOCKET2_Y = 132.0f;
	// Places
	constexpr float SHOP_CARD_X = 984.0f, SHOP_CARD_Y = 744.0f;
	constexpr float SHOP_ITEM_X = 1416.0f, SHOP_ITEM_Y = 744.0f;
	constexpr float SAVE_PLAZA_X = 1064.0f, SAVE_PLAZA_Y = 1192.0f;
	constexpr float SAVE_DYAD_X = 536.0f, SAVE_DYAD_Y = 1096.0f;
	constexpr float SAVE_SCRIPT_X = 2184.0f, SAVE_SCRIPT_Y = 824.0f;
	constexpr float SAVE_CHAT_X = -56.0f, SAVE_CHAT_Y = 2344.0f;
	constexpr float SAVE_ARCH_X = 1272.0f, SAVE_ARCH_Y = 3064.0f;
	constexpr float HEAL_PLAZA_X = 1336.0f, HEAL_PLAZA_Y = 1192.0f;
	constexpr float HEAL_DYAD_X = -600.0f, HEAL_DYAD_Y = 1096.0f;
	constexpr float HEAL_SCRIPT_X = 2936.0f, HEAL_SCRIPT_Y = 824.0f;
	constexpr float HEAL_CHAT_X = 664.0f, HEAL_CHAT_Y = 2344.0f;
	constexpr float HEAL_GARDEN_X = 2104.0f, HEAL_GARDEN_Y = 2664.0f;
	constexpr float NPC_DYAD_X = -40.0f, NPC_DYAD_Y = 488.0f;
	constexpr float NPC_DYAD2_X = -40.0f, NPC_DYAD2_Y = 1624.0f;
	constexpr float NPC_SCRIPT_X = 2552.0f, NPC_SCRIPT_Y = 472.0f;
	constexpr float NPC_SCRIPT2_X = 2552.0f, NPC_SCRIPT2_Y = 1256.0f;
	constexpr float NPC_CHAT_X = 296.0f, NPC_CHAT_Y = 2136.0f;
	constexpr float NPC_CHAT2_X = -344.0f, NPC_CHAT2_Y = 2408.0f;
	constexpr float NPC_GARDEN_X = 2104.0f, NPC_GARDEN_Y = 2296.0f;
	constexpr float CHEST_DYAD_X = -200.0f, CHEST_DYAD_Y = 1592.0f;
	constexpr float CHEST_DYAD2_X = 136.0f, CHEST_DYAD2_Y = 1592.0f;
	constexpr float CHEST_PIER_X = -1192.0f, CHEST_PIER_Y = 968.0f;
	constexpr float CHEST_SCRIPT_X = 3624.0f, CHEST_SCRIPT_Y = 968.0f;
	constexpr float CHEST_SCRIPT2_X = 2312.0f, CHEST_SCRIPT2_Y = 1256.0f;
	constexpr float CHEST_CHAT_X = -536.0f, CHEST_CHAT_Y = 2408.0f;
	constexpr float CHEST_CHAT2_X = 312.0f, CHEST_CHAT2_Y = 3112.0f;
	constexpr float CHEST_GARDEN_X = 2936.0f, CHEST_GARDEN_Y = 2408.0f;
	constexpr float CHEST_ARCH_W_X = 760.0f, CHEST_ARCH_W_Y = 2936.0f;
	constexpr float CHEST_ARCH_E_X = 1800.0f, CHEST_ARCH_E_Y = 2936.0f;

	struct EnemyDef { float x, y; const char* id; std::vector<std::string> types; bool isRand; bool isGlobal; int district; };
	// district: 0 dyad, 1 script, 2 chat, 3 garden, 4 archive
	inline const std::vector<EnemyDef>& Enemies() {
		static const std::vector<EnemyDef> list = {
			{ 424.0f, 936.0f, "ah_dya_01", { "DemonEyeEnemy" }, false, false, 0 },
			{ -24.0f, 1480.0f, "ah_dya_02", { "KeyeEnemy", "DemonEyeEnemy" }, true, false, 0 },
			{ 136.0f, 728.0f, "ah_dya_03", { "WarlockEnemy", "DemonEyeEnemy" }, false, false, 0 },
			{ -696.0f, 824.0f, "ah_dya_04", { "KeyeEnemy" }, false, false, 0 },
			{ -1032.0f, 888.0f, "ah_dya_05", { "WarlockEnemy" }, false, false, 0 },
			{ 2360.0f, 280.0f, "ah_scr_01", { "KernelEnemy", "VampireBatEnemy" }, false, false, 1 },
			{ 2808.0f, 776.0f, "ah_scr_02", { "MimicEnemy" }, false, false, 1 },
			{ 2408.0f, 824.0f, "ah_scr_03", { "WarlockEnemy", "KernelEnemy" }, false, false, 1 },
			{ 2936.0f, 424.0f, "ah_scr_04", { "KeyeEnemy", "MimicEnemy" }, true, false, 1 },
			{ 2056.0f, 904.0f, "ah_scr_05", { "DemonEyeEnemy", "DemonEyeEnemy" }, false, false, 1 },
			{ 2184.0f, 1256.0f, "ah_scr_06", { "KernelEnemy" }, false, false, 1 },
			{ 3096.0f, 1048.0f, "ah_scr_07", { "VampireBatEnemy", "VampireBatEnemy" }, false, false, 1 },
			{ 280.0f, 2760.0f, "ah_cha_01", { "VampireBatEnemy", "DemonEyeEnemy" }, false, false, 2 },
			{ 152.0f, 2040.0f, "ah_cha_02", { "MimicEnemy", "KeyeEnemy" }, true, false, 2 },
			{ 536.0f, 2312.0f, "ah_cha_03", { "VampireBatEnemy", "VampireBatEnemy" }, false, false, 2 },
			{ 392.0f, 3000.0f, "ah_cha_04", { "KernelEnemy", "WarlockEnemy" }, true, false, 2 },
			{ 488.0f, 2040.0f, "ah_cha_05", { "DemonEyeEnemy" }, false, false, 2 },
			{ 1976.0f, 2600.0f, "ah_gar_01", { "MimicEnemy", "MimicEnemy" }, false, false, 3 },
			{ 2264.0f, 536.0f, "ah_gar_02", { "KernelEnemy", "VampireBatEnemy" }, true, false, 3 },
			{ 2264.0f, 2488.0f, "ah_gar_03", { "WarlockEnemy" }, false, false, 3 },
			{ 3448.0f, 1080.0f, "ah_gar_04", { "KeyeEnemy", "DemonEyeEnemy" }, true, false, 3 },
			{ 936.0f, 2904.0f, "ah_arc_01", { "WarlockEnemy", "KernelEnemy" }, false, false, 4 },
			{ 1432.0f, 3096.0f, "ah_arc_02", { "WarlockEnemy", "WarlockEnemy" }, true, false, 4 },
			{ 1688.0f, 2920.0f, "ah_arc_03", { "KeyeEnemy", "WarlockEnemy", "DemonEyeEnemy" }, false, false, 4 },
			{ 1208.0f, 2952.0f, "ah_arc_04", { "MimicEnemy", "KernelEnemy" }, true, false, 4 },
			{ 2840.0f, 1224.0f, "ah_scr_90", {  }, false, true, 1 },
			{ 88.0f, 2968.0f, "ah_cha_90", {  }, false, true, 2 },
			{ 2744.0f, 2424.0f, "ah_gar_90", {  }, false, true, 3 },
		};
		return list;
	}
}}
