/*
 * Centralized GTA VI RVAs and struct offsets for Xbox Series 1.0.2.1
 * (game_scarlett_master.exe, build 1794606036).
 *
 * When porting to a new game build, update the RVAs here first; each feature's
 * signature check (*_check / *_ok) verifies the target prologue before use.
 */
#ifndef FLORIDA_OFFSETS_H
#define FLORIDA_OFFSETS_H

#define FLORIDA_GAME_BUILD_ID "1794606036 (Xbox Series 1.0.2.1)"

/* ---- UI / Textures / Render Targets ---- */
#define TXD_REQUEST_RVA        0x0045eaf0u
#define RT_LOOKUP_RVA          0x044f3010u
#define RT_REGISTER_RVA        0x044f9770u
#define RT_RELEASE_RVA         0x044fa790u
#define DRAW_BUFFER_RVA        0x0a210d10u

/* ---- Notifications & Audio ---- */
#define NT_MGR_RVA             0x078aef28u
#define NT_OBJ_MGR_RVA         0x09e24de8u
#define SND_PLAY_RVA           0x01d28d60u
#define SND_OBJ_RVA            0x0ab43450u

/* ---- Visuals / PostFX / DOF ---- */
#define VX_MAP                 0x0ab468c0u
#define VX_LOOKUP              0x00494d20u
#define VX_APPLY               0x052a9890u
#define VX_DOF_OBJ             0x09e24e70u
#define VX_REGION              0x07453dbcu
#define VX_BLUR_A              0x092c7688u
#define VX_BLUR_B              0x092c768cu

/* ---- Entity Pool & Object ECS ---- */
#define EP_POOL_RVA            0x0abbe2e8u
#define EP_TOREF_RVA           0x002a6520u
#define EP_COMP66_RVA          0x050bb780u
#define EP_COMP14C_RVA         0x04dd11b0u
#define EP_MODELINFO_RVA       0x04e929d0u

/* ---- World Doors (CDoorComponent ECS comp 0x05 -> CDoorSystemData) ---- */
#define DOOR_ECS_NCOMP_RVA     0x0abbe024ull
#define DOOR_ECS_INDEX_RVA     0x0abbe030ull
#define DOOR_ECS_MGR_RVA       0x0abbe040ull
#define DOOR_APPLY_REQ_RVA     0x01360120ull
#define DOOR_CLEAR_LYR_RVA     0x01219100ull

/* ---- Script Engine / Locks / Blips ---- */
#define BLIP_POOL_RVA          0x07bc6828u
#define BLIP_RELEASE_ALL_RVA   0x00bd3130u
#define SCRIPT_LOCK_RVA        0x0aad44e0u
#define LOCK_ENTER_RVA         0x00004b40u
#define LOCK_LEAVE_RVA         0x04d9dab0u
#define SCRIPT_RES_FIND_RVA    0x0548f2d0u
#define SCRIPT_RES_ADD_RVA     0x00d3b950u
#define SCRIPT_RES_REL_RVA     0x00bd31e0u
#define SCRIPT_HANDLER_NOW_RVA 0x00a54d90u
#define SCRIPT_OLD_HEAP_RVA    0x0abce1e8u
#define SCRIPT_CALL_RVA        0x03de1f10u /* script_call(thread, fnref, argc, args, ret, retc), from chiev-vi */
#define SCRIPT_HEAP_ENTER_RVA  0x00644b10u /* (saved*, heap index) */
#define SCRIPT_HEAP_LEAVE_RVA  0x00644920u /* (saved*) */

/* ---- Weather / Snow / Water / Gore ---- */
#define WX_RVA                 0x0ab45e80u
#define SNOW_READER_RVA        0x01f6d020u
#define SNOW_LEVEL_RVA         0x0ab46408u
#define WL_STRUCT_RVA          0x092db3b0u
#define WL_LEVEL_RVA           0x0a91d744u
#define WK_MAP_RVA             0x0ab46948u
#define GR_F1_RVA              0x0a9b0524u
#define GR_F2_RVA              0x0ab3cbc4u
#define GR_B_RVA               0x0a9b0528u

/* ---- Shoot Anywhere / Interior Weapon & Firing Restrictions ---- */
#define SA_IS_POS_RESTR_RVA    0x005778d0ull
#define SA_FIND_VOL_RVA        0x05289540ull
#define SA_SET_CUR_WEAP_RVA    0x04aa2e50ull
#define SA_DISABLE_INPUT_RVA   0x0198c8a0ull
#define SA_DIS_CTRL_ACT_RVA    0x04bed290ull
#define SA_DIS_FIRE_RET_A_RVA  0x0451a487ull
#define SA_DIS_FIRE_RET_B_RVA  0x0451a4aeull

/* ---- Inventory / Peds / Relationships / Consumables ---- */
#define CPED_RVA               0x0526e340u
#define INV_CPED_RVA           CPED_RVA
#define INV_OF_RVA             0x004dd470u
#define INV_GIVE_RVA           0x02ec47e0u
#define INV_COUNT_RVA          0x00d15860u
#define INV_FIND_RVA           0x02ec22c0u
#define INV_REG_RVA            0x03338d40u
#define INV_REFUSED_RVA        0x0ab3cd80u
#define REL_OBJ_RVA            0x0a94b7a8u
#define CS_TAG_RVA             0x024b7330u
#define CS_LOOKUP_RVA          0x00b1ed80u
#define CS_REG_RVA             0x09df78e0u

/* ---- Outfits / Models / Animations ---- */
#define OUTFIT_REC_RVA         0x078a34d8u
#define OUTFIT_REC_COUNT_RVA   0x078a34d4u
#define OUTFIT_BUILD_RVA       0x027993d0u
#define OUTFIT_ITEM_RVA        0x00065fb0u
#define OUTFIT_KEEP_RVA        0x011d6060u
#define OC_MAP_RVA             0x0ab566c0u
#define OC_LOOKUP_RVA          0x03e24460u
#define RO_ENTRY_RVA           0x01d6fce0u
#define RO_MAKE_RVA            0x027946f0u
#define RO_LOAD_RVA            0x007a0e80u
#define RO_FREE_RVA            0x00c3c670u
#define PMX_MAP_RVA            0x076d5cd0u
#define PMX_STORE_RVA          0x076d5c98u
#define PMX_LOOKUP_RVA         0x000bf810u
#define PMX_INFO_RVA           0x04e929d0u
#define ANIM_MAP_RVA           0x0ab3ce78u
#define ANIM_POOL_RVA          0x0ab3ce30u
#define ANIM_REMAP_RVA         0x00311360u

/* ---- First-Person Camera Patch ---- */
#define FP_CALL_SITE           0x04224457u
#define FP_SWITCH_RVA          0x00aa00f0u
#define FP_VTABLE_RVA          0x065b7d70u
#define FP_UPDATE_RVA          0x042240e0u
#define FP_MODE_OFF            0x98u
#define FP_REQ_OFF             0xa8u

#endif /* FLORIDA_OFFSETS_H */
