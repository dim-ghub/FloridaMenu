/* Generated (once, by a script kept with the PS5 material) from the PS5 menu (v0.5b). */
#pragma once
#include <stdint.h>

/* Spawn Vehicle side panel: model hash -> picture (table 0x192090, PS5 index in the comment). */
typedef struct vehicle_image { uint64_t model, image; } vehicle_image;
/* Give weapon side panel: weapon hash (record +8) -> picture (0x191e20 / 0x191aa0),
 * square: drawn half as wide (0x19d290). */
typedef struct weapon_image { uint32_t hash; uint8_t square; uint64_t image; } weapon_image;

#define VEHICLE_IMAGES 278
#define WEAPON_IMAGES 74

static const vehicle_image vehicle_images[VEHICLE_IMAGES] = {
    {0x53a3f4ae497e0c3bull, 0xbb19b32e7e3ee2f5ull}, /* 0 */
    {0xfc18ef4cce88602dull, 0x873bb9be58b1f5f7ull}, /* 1 */
    {0xc5dfeb180225a12aull, 0xa491a453bc5e0d15ull}, /* 2 */
    {0x98616824b640027aull, 0x853c533a000297c5ull}, /* 3 */
    {0xb6d4dcd1e5accbe0ull, 0x28c4c20d17bacb7full}, /* 4 */
    {0xe2db600c92ac9f01ull, 0xf58a649e2e0d28e3ull}, /* 5 */
    {0x4892be1f9e76de37ull, 0x2e50f6b872d2a33bull}, /* 6 */
    {0x4a107770fe63d53aull, 0x9678230fe6c3d7a9ull}, /* 7 */
    {0xab50f48174204e80ull, 0xae8bd287a5d6183dull}, /* 8 */
    {0xf061c09618df81f2ull, 0xb5d0341ee4172cf3ull}, /* 9 */
    {0xeaaf21f38026627dull, 0x3b7d228373f31f84ull}, /* 10 */
    {0x96f79e5e3405b7e9ull, 0x87f4ce6a6418b95eull}, /* 11 */
    {0xd3a19cece719c563ull, 0x17f8f577dafcd23bull}, /* 12 */
    {0x4c4015feb328af2cull, 0x1d8d36576c77b53full}, /* 13 */
    {0x45f41128d3e3cce2ull, 0x8dcaf737ba1eedc0ull}, /* 14 */
    {0xe37cf089bdafe9f0ull, 0xe493f173e8cf0d15ull}, /* 15 */
    {0xd97cb42a0c5cc67dull, 0x1dd60a0adf98ebe1ull}, /* 16 */
    {0x503d4b6178ed53ffull, 0x32973823b26242c6ull}, /* 17 */
    {0x17e47fd641c94862ull, 0xf75b5de6429e66fbull}, /* 18 */
    {0xa7f6af9f0637077cull, 0xd10c3d2e29d30b1full}, /* 19 */
    {0xd71b36a1bd18a62cull, 0x3e135f3f74f00dc4ull}, /* 20 */
    {0xd15b07ba93b816bdull, 0xa6a22e3347a558b6ull}, /* 21 */
    {0x541613f9417c82baull, 0x13e82077fda345f7ull}, /* 22 */
    {0x3ff96578a9e94cceull, 0x8b60dce962589e28ull}, /* 23 */
    {0xe5735c4129014981ull, 0x83d3cbf4ffa1291aull}, /* 24 */
    {0x3d45e1e69ec09232ull, 0x2c0fb1b1206440c4ull}, /* 25 */
    {0x606b327520962239ull, 0x376e3d8b79810991ull}, /* 26 */
    {0x4d2a4f546914f0a4ull, 0xa255c1a9d806399bull}, /* 27 */
    {0x5e9e7a5f19dc7a1aull, 0x20ea1c37bcda2a37ull}, /* 28 */
    {0x6b51dde796318472ull, 0xc1770b2c34d20bccull}, /* 29 */
    {0xa6476a758597b199ull, 0xfcb93d9e4bc7ca87ull}, /* 30 */
    {0x01a1ae9ab2380f78ull, 0xb3de70322eb43d6full}, /* 31 */
    {0x72d7bf7ed381ca0cull, 0x7821029302eebfbfull}, /* 32 */
    {0x89a0fb6c8537830eull, 0x0af4efb6c20a0e02ull}, /* 33 */
    {0x1e4c5b339626c217ull, 0x590fd14e6e4e7a24ull}, /* 34 */
    {0xb59ffda014cf5c1aull, 0x85de1b8a2d8dd8f8ull}, /* 35 */
    {0x2f81c06cc0a606b0ull, 0x8c5a6d1c49d9bd36ull}, /* 36 */
    {0x263bed25be0a4afaull, 0x24d8944d7d9cf792ull}, /* 37 */
    {0xab8a9425d879b1c4ull, 0x69f4f05f23ec664eull}, /* 38 */
    {0x7d409a35dad5745bull, 0x60d831f7ce23a0a5ull}, /* 39 */
    {0xfd7543f31248ca3aull, 0x18eaa9cc84132056ull}, /* 40 */
    {0xc5101d817a676095ull, 0x59dc9ebd26985f11ull}, /* 41 */
    {0x3a3b70bc9faedee9ull, 0x4fbfd91978e44b12ull}, /* 42 */
    {0x23c17ee8ed35894aull, 0x0ac6ef210606f494ull}, /* 43 */
    {0x460ae9e4bc7992d1ull, 0x7f1c54eec04fbe2aull}, /* 44 */
    {0x321b763d05866badull, 0x776be63cd3e8b89bull}, /* 45 */
    {0xe0e74980beb45423ull, 0x2d8b15ba4c0b230eull}, /* 46 */
    {0xc9b18cf6b7ccf553ull, 0x6f1688521f0494cbull}, /* 47 */
    {0xd8ad81c94214c243ull, 0x01575ff7bc2afd7full}, /* 48 */
    {0xebfc100021ce01e2ull, 0x28a4d90cf4b05c12ull}, /* 49 */
    {0xf213540d1a44a7f7ull, 0x18a79b369f4af4c2ull}, /* 50 */
    {0xab82b7e169e2278eull, 0xefa213c6724397feull}, /* 51 */
    {0x370be17e0b6b7ed5ull, 0x8322cfb2342df1d1ull}, /* 52 */
    {0x4491dd0c59ff2889ull, 0x4a794af790cfcae2ull}, /* 53 */
    {0xcad62db35e82d608ull, 0x023c1a15ea019a24ull}, /* 54 */
    {0x30034415462a23e1ull, 0xd10a177c2a69b23bull}, /* 55 */
    {0xe35f4c932b2e9c3full, 0x3ce02300d5c8e8d3ull}, /* 56 */
    {0xda58f0e6efc40711ull, 0x5973c6c68482d630ull}, /* 57 */
    {0x6ca96923a869ba29ull, 0x1b8d1928ad999fdaull}, /* 58 */
    {0x3e06c57806fdecd2ull, 0x1fb6cf299e47d033ull}, /* 59 */
    {0xf2ae22b4ff884488ull, 0x5a87d86d145d8491ull}, /* 60 */
    {0x006fb8715d528caeull, 0xb5f0e151f2b431a2ull}, /* 61 */
    {0x08b52b6b0c6d8f2cull, 0xf8ac2f42d43bf9edull}, /* 62 */
    {0xd13c87879edbae35ull, 0x57e21ac6a764ea89ull}, /* 63 */
    {0x5c47104599aa0b25ull, 0xb2169b2a71f6d359ull}, /* 64 */
    {0x10b562dec1e138aaull, 0x73e72509f3601bfbull}, /* 65 */
    {0x8db3b5e206eaca67ull, 0x6ff6247219cc7612ull}, /* 66 */
    {0x1a57dbc37e9f7092ull, 0x2a3ac67b27a789c6ull}, /* 67 */
    {0xd9b8ece077b55d68ull, 0xacfb638e4eae5bcfull}, /* 68 */
    {0xd955dff62d34d472ull, 0x095c97e7401f872aull}, /* 69 */
    {0xa8f68ce7e46e0d83ull, 0x6f33c427052e94daull}, /* 70 */
    {0xf859babfba9680c7ull, 0x4682c9e7d535967dull}, /* 71 */
    {0x910b1f8191b0be04ull, 0x810c508b1c19910cull}, /* 72 */
    {0x4d7d198c1208432dull, 0xbd826844dc65723aull}, /* 73 */
    {0xe72c86983fef4c16ull, 0xcee835474b3fe2dcull}, /* 74 */
    {0x7bc49229355a3150ull, 0x4123c1146355777cull}, /* 75 */
    {0xb0be6e84d970fc62ull, 0xa347dca7cd8948ceull}, /* 76 */
    {0x4f973e5e23201eb3ull, 0xd73e4b47e6268620ull}, /* 77 */
    {0x3907b800d6180fb1ull, 0x10c16efcc9dca08dull}, /* 78 */
    {0x334a71c4c0f2e29eull, 0xc58eec78618dfb1cull}, /* 79 */
    {0xfc18bb001eeeab2full, 0x9c614c2015971b7cull}, /* 80 */
    {0x2334ad44ed971ff4ull, 0xd88be6b046b055e2ull}, /* 81 */
    {0x4956e53afb9ae09aull, 0x7d4c6f847e91b3b4ull}, /* 82 */
    {0x48ae8b3ad2bcf538ull, 0xd75b81c62f6a350full}, /* 83 */
    {0x72373068d9e0599eull, 0x534f0124a16be9dcull}, /* 84 */
    {0xbf0a70c52349c98full, 0xfe40a7af083690ecull}, /* 85 */
    {0x973e6181f0d879ddull, 0x3853b5f5fe6869b9ull}, /* 86 */
    {0x72439f02ba1a9ac3ull, 0xfd4eb2bcb2a8f1bdull}, /* 87 */
    {0xfd47a5ec186f2e11ull, 0x5a6dc0a74c993307ull}, /* 88 */
    {0xb30f87fe30ca5ac0ull, 0xa41721d77da63eeeull}, /* 89 */
    {0x78bde0055076a5deull, 0x24c8e34264944c58ull}, /* 90 */
    {0x81c17fd1616d25f4ull, 0x82aa28447aa0a0a7ull}, /* 91 */
    {0x2c2aed8cdc208c27ull, 0x78174323d9ebe922ull}, /* 92 */
    {0x096412be222f408bull, 0x4881acd5e4acea93ull}, /* 93 */
    {0xf2126b1fe8e6e83cull, 0x7dc19e9c1da5e666ull}, /* 94 */
    {0x96ced66c211414edull, 0x60a63d3f771da9b2ull}, /* 95 */
    {0xf6a2671db763f034ull, 0xaef3a5a1a27e3590ull}, /* 96 */
    {0x233129ad7f008ccfull, 0xdcbac36969d2de5aull}, /* 97 */
    {0xac66da55bed1eb5full, 0x2576316ea732fe1full}, /* 98 */
    {0x40992ee4e6b8203dull, 0x95e4b6e18df4dc7cull}, /* 99 */
    {0xe10ec77986103679ull, 0x1f5260669ae1cbb8ull}, /* 100 */
    {0x109c27150483cb0full, 0x1da8f9f5f51d275aull}, /* 101 */
    {0x1226efafee3cce80ull, 0xe5722a66ecb141c2ull}, /* 102 */
    {0xeaa63c6e490a96d5ull, 0xa1e49ac290da8242ull}, /* 103 */
    {0x879e06ecbd2569e2ull, 0x8285b5e0cfdca409ull}, /* 104 */
    {0xfdf0d712cd97f52cull, 0x193adc17a8bdc898ull}, /* 105 */
    {0xdfedafe6af0544caull, 0x6284ba226e5c3a29ull}, /* 106 */
    {0x0969e976d376e60bull, 0xe9828af1bc8a58c1ull}, /* 107 */
    {0x218ed6596df2b209ull, 0xa9ea4b826d2952d9ull}, /* 108 */
    {0xbfb1b6cf400d352aull, 0x53d68b4585299ce4ull}, /* 109 */
    {0xa50f1e0137dd851full, 0x0fdbde65ea418f0cull}, /* 110 */
    {0x98df87f7f6f8963dull, 0x84d519f2942cb271ull}, /* 111 */
    {0xa01897a6cc17886aull, 0x3a18cbf462e46495ull}, /* 112 */
    {0x4baa0f622bbab2adull, 0x7a20f213587fad86ull}, /* 113 */
    {0x81bdc927ee9c8d03ull, 0xba112e47040fdbd6ull}, /* 114 */
    {0x6034e585c058fd02ull, 0x6ab445efc00127d8ull}, /* 115 */
    {0x8f3af4a6d6096ae5ull, 0xb938d0064a2097acull}, /* 116 */
    {0x9f29df31fb88898full, 0x00e4d44b9673e9bbull}, /* 117 */
    {0xb9b9435df4f32ce5ull, 0xa0a363cc859c0a55ull}, /* 118 */
    {0x5003005b5d442414ull, 0x262573a0e878a0edull}, /* 119 */
    {0x72ff33cb56cbafcbull, 0x8cc23f3c45d751e7ull}, /* 120 */
    {0xdeac79748cd8cb2cull, 0x51afcb471ddf2709ull}, /* 121 */
    {0xaebbe86dff3fac68ull, 0x6ecd94725e4d3878ull}, /* 122 */
    {0x2e0b7176d1978a5cull, 0xc32ce95e31dae025ull}, /* 123 */
    {0x65a46d35b8a9cfadull, 0x744da06784376c77ull}, /* 124 */
    {0x42dc813eb4c33611ull, 0x693066450f7f8f42ull}, /* 125 */
    {0xf8725d4d916c3935ull, 0x3e4cbf457e7a76e1ull}, /* 126 */
    {0x0bf60e4074345147ull, 0x28a7ecf7735accecull}, /* 127 */
    {0xfdc2384703533c75ull, 0x22253f26a934241bull}, /* 128 */
    {0xe6d023b848f1a02cull, 0x1e3a594acaa273e8ull}, /* 129 */
    {0x2c53994d504cb073ull, 0x0178ae3400f42223ull}, /* 130 */
    {0x272cfea2b47c0a26ull, 0x5c7d88a340663474ull}, /* 131 */
    {0x1798b68c10f9c5d6ull, 0xf1083ba4d35a48ccull}, /* 132 */
    {0xfd9fb6022cd2e727ull, 0xd1643b18325888d5ull}, /* 133 */
    {0x5414b212485df7c9ull, 0xe568dae7ab872b9bull}, /* 134 */
    {0x0bc314db3e5ff14full, 0xe37070fbae1e9766ull}, /* 135 */
    {0xb74b3dc9ef39491eull, 0xea4675bdac07b013ull}, /* 136 */
    {0x896c98e9e590c2ebull, 0x237635b1a097b72cull}, /* 137 */
    {0xae4c6db4025ab2feull, 0x727f00b3cb5e4804ull}, /* 138 */
    {0xa3ba78a119b73731ull, 0x6b20ea5f297ae86eull}, /* 139 */
    {0xe1548070616d0eaaull, 0xf482e9c8f6f2145bull}, /* 140 */
    {0x047f7e807b407545ull, 0x67b9b9ba78f40de7ull}, /* 141 */
    {0xf72d33977c9e3bbbull, 0x3bfb83cf9df3214dull}, /* 142 */
    {0x1064ea864c37f874ull, 0xe7af903ca0e4efd6ull}, /* 143 */
    {0xefbde46d13a6e565ull, 0xcda49fdfaf5a280eull}, /* 144 */
    {0x6d2e53bdc0867be1ull, 0xef4cf891bebf89d0ull}, /* 145 */
    {0x21d5061307a28edcull, 0x6029ba0be491c80bull}, /* 146 */
    {0x071f190f26c024ccull, 0x7ceb31568d396f95ull}, /* 147 */
    {0xf1f7ff01f23fe089ull, 0xe38f78e1196b2dacull}, /* 148 */
    {0x72b512241f9bb986ull, 0x94f22612f4be79b4ull}, /* 149 */
    {0xc38702a78b32861bull, 0xe6a650e439897cbcull}, /* 150 */
    {0xafb9906d03f76a66ull, 0xb27e83fc64aebdb3ull}, /* 151 */
    {0xfbe64412fd712ce6ull, 0x732303335c72c5e2ull}, /* 152 */
    {0xcece28cc3ed61d3eull, 0x2eeb79f92c815492ull}, /* 153 */
    {0x17cbd2686317a450ull, 0x1a3f038acf2bd608ull}, /* 154 */
    {0xbcaf15c845737bddull, 0x1a49b5639db158feull}, /* 155 */
    {0x9694ffec76339500ull, 0xf600d42783bd65d3ull}, /* 156 */
    {0x96e180fbd7265f71ull, 0x2de631e4959be9a1ull}, /* 157 */
    {0x303fce14bf767611ull, 0xe95ef90aff3106abull}, /* 158 */
    {0x94a0ad092c470c9dull, 0x97e7c783fe617b71ull}, /* 159 */
    {0x736d06980a834213ull, 0x6bad6797e951930bull}, /* 160 */
    {0x0664e3ecef2012c2ull, 0xe9103e5ab7b52195ull}, /* 161 */
    {0xbbe573f0b7da49a8ull, 0xee8ef9672b32fd39ull}, /* 162 */
    {0xc63881012176a9d4ull, 0x6f7138c81e60baa8ull}, /* 163 */
    {0x87b6c9b709dd0b2full, 0x2e2ea7b404420292ull}, /* 164 */
    {0x8ea8fc103c513f9aull, 0x15655578517ed372ull}, /* 165 */
    {0xc7f646cd87f9a2f4ull, 0x418e173bd1f1477eull}, /* 166 */
    {0x3e6c5cf47eb6609dull, 0x735985b517d3e3fbull}, /* 167 */
    {0x502184dcceadec47ull, 0xba208ef5fc4ad903ull}, /* 168 */
    {0xa31effe428b7274cull, 0x79ef1f43e5408a71ull}, /* 169 */
    {0xa4e829b7e368ef47ull, 0x9c8f9d56c42882b5ull}, /* 170 */
    {0x036fe6fd0a3959a0ull, 0xc0660595a8df5b46ull}, /* 171 */
    {0x10d323d555ac74dbull, 0xc576e1f6d9b7656aull}, /* 173 */
    {0x074c429dde950bc5ull, 0xd3bcc902cb930eafull}, /* 174 */
    {0x9e726dffc8d22decull, 0xeec416d748b8a810ull}, /* 175 */
    {0xabc6a0af403d7b74ull, 0xaee49ef6eb7c61a7ull}, /* 176 */
    {0xc6886898e7aae4afull, 0x1544feb7dcbf72e0ull}, /* 177 */
    {0x64c00b97dcd65192ull, 0x9d3964cf9bc82fdbull}, /* 178 */
    {0x70d54e4d43616bcbull, 0x2d7d03fd721d0ec1ull}, /* 179 */
    {0xc90b5928e300da7full, 0x44bfe17729806005ull}, /* 180 */
    {0x475005fa83394e3eull, 0x298c691077215a0cull}, /* 181 */
    {0x80e3e11fe143afd4ull, 0x28cefc2e57d92b45ull}, /* 182 */
    {0x51fe21298ab08763ull, 0x9fea4420c4a42429ull}, /* 183 */
    {0xb8a9409bd69c586cull, 0xf5bd2fbb60b54a3eull}, /* 184 */
    {0x0af5430c4343839eull, 0x9fb72255d7bbe28aull}, /* 185 */
    {0xeed924e131e0f119ull, 0x2854e940ce791294ull}, /* 186 */
    {0x10880fec5b245c35ull, 0x558dc01db750195dull}, /* 187 */
    {0x56a1339ab42cc155ull, 0x963a23713ccb1d03ull}, /* 188 */
    {0xc82c4abaac7897a2ull, 0x771e370b420ba952ull}, /* 189 */
    {0x7929be798b1d0469ull, 0x4a6d207aa7e9c858ull}, /* 190 */
    {0xe8c66ff6f335d9c2ull, 0xbf44e2be0c6332a2ull}, /* 191 */
    {0xca0d7cd291657c2aull, 0xf2d3f7dcedd09798ull}, /* 192 */
    {0xeb823ea1daee0460ull, 0xabd8cdf6f3fb7394ull}, /* 193 */
    {0x253f459366e7dc59ull, 0xe51eff0ec961425eull}, /* 194 */
    {0xc5bd523449a93c6full, 0x22a839a614c9da78ull}, /* 195 */
    {0x14b868d41cbf2b96ull, 0x8e9f3ebb5289b5b5ull}, /* 196 */
    {0x12ad0beccb5de87cull, 0x3d3f586c16662534ull}, /* 197 */
    {0x743d62fabe07d567ull, 0x39c1df701a8334e9ull}, /* 198 */
    {0x3b2b126772b99471ull, 0x8214d7daa4a409c9ull}, /* 199 */
    {0xb65a13c589daa389ull, 0xa8977d3bdcc4662aull}, /* 200 */
    {0xaf87f68524660d3cull, 0xa2cc04ce926e9e50ull}, /* 202 */
    {0x4788466d317ac90cull, 0x779dad3593b9f8d7ull}, /* 203 */
    {0xbacefd457e065833ull, 0x6add33cf16bc626cull}, /* 204 */
    {0x32c29d59d28acf7aull, 0x464d2e0e08f74e13ull}, /* 205 */
    {0x786497c08fd081f8ull, 0x9c1806b8b62e3bf4ull}, /* 206 */
    {0x9b5ffa9d722ef2d7ull, 0xe66be3809c642890ull}, /* 207 */
    {0x1d607a69053f1e1dull, 0x73b7175376f0ab33ull}, /* 208 */
    {0x00408eadca42bef4ull, 0x9425710d0003d2e9ull}, /* 209 */
    {0x22e9ae3cd4dc5effull, 0x23dcea5250091bbeull}, /* 210 */
    {0x5c11a6e01395a464ull, 0x61b52dc549c351d6ull}, /* 211 */
    {0x59428f74a4ff74e6ull, 0x854c77144fd73170ull}, /* 212 */
    {0x1894b0c683e7e218ull, 0x32263b7a4b7698f1ull}, /* 213 */
    {0xfa7e8f53297907dcull, 0xed9453e424f718c9ull}, /* 214 */
    {0x132aa45ae110fedbull, 0x7536c20c5082c193ull}, /* 215 */
    {0x13be53d008ce965full, 0x0aaa0f30ee326bacull}, /* 216 */
    {0x964e35f77d2e6f77ull, 0x72073f00f89defadull}, /* 217 */
    {0x27169b29eb40b641ull, 0x54cecdfba76dae6eull}, /* 218 */
    {0x785d0aefe4dfabbbull, 0xd67c6be4b9734d6cull}, /* 219 */
    {0xa63baa8e11cbbcffull, 0xfc391e00bf6aaf06ull}, /* 220 */
    {0x58fc7079f9a30abaull, 0x95bae73d6b7c3d13ull}, /* 223 */
    {0x1b71d2901009eb57ull, 0x514ace6d9de0cabeull}, /* 225 */
    {0x82db2b6c2c21a79aull, 0x0f1b9bf35a7f806dull}, /* 226 */
    {0x8be72b3190f3264eull, 0x0d11c8236143a297ull}, /* 227 */
    {0xd1ac77f0e14dbc67ull, 0xa350048b87202b51ull}, /* 228 */
    {0xc4b9356855245200ull, 0x8b00f3f7690fad78ull}, /* 229 */
    {0x719e595bd68e4625ull, 0xf19bdce10530c1ddull}, /* 230 */
    {0xa10bb1f7eda7d841ull, 0xb84bcb20677fbd48ull}, /* 231 */
    {0x01707a893e970344ull, 0xade834ac154a4417ull}, /* 232 */
    {0xafbe251620daf34dull, 0x9cb00cb26dd8c128ull}, /* 233 */
    {0xa44599a225b944eeull, 0x5959143d4071847aull}, /* 234 */
    {0xf9c61f0e90752bedull, 0x6ddfdd2827fabeedull}, /* 235 */
    {0x67a1cbfe0addfd54ull, 0x1289ed0c5e9ea714ull}, /* 236 */
    {0xe083106878133705ull, 0x189ca285992c730aull}, /* 237 */
    {0x6c0088be0b1440a1ull, 0x781eedb06aec8141ull}, /* 238 */
    {0xa12d0adfb58e0bc1ull, 0x40d7ed7920b9848eull}, /* 239 */
    {0x3b0670bea7102573ull, 0x7a32ee7265bbd2cdull}, /* 240 */
    {0x4987c27afc041e6dull, 0x50437e356b071f77ull}, /* 241 */
    {0x0bb9fdefc4bde3dbull, 0xe6a1758463e42e95ull}, /* 242 */
    {0x9f174535f0776a5bull, 0x34b25d8611dab705ull}, /* 243 */
    {0x3e44c05a19e2ebbdull, 0xe1e6612ec40baba8ull}, /* 244 */
    {0x833f7939ecb6a4e3ull, 0x04514f31b1cf2288ull}, /* 245 */
    {0x4f0a932de35a0e73ull, 0xfa8e98671003479cull}, /* 246 */
    {0xb1aabbe379e6c06bull, 0x49dddaca2dc040b6ull}, /* 247 */
    {0xddef8843112b2f92ull, 0xd556cfd92981ccd6ull}, /* 248 */
    {0x813b4b530e463889ull, 0x51895ed160aa3b74ull}, /* 249 */
    {0xa2d98d0bff75babbull, 0x11b50dd4179eca1dull}, /* 250 */
    {0x585d8e38d55ed8b4ull, 0x1900910ed7861535ull}, /* 251 */
    {0x449a8943a9da8b26ull, 0x2406b39f6a343a08ull}, /* 252 */
    {0x2e5f37f8732e594full, 0xbf5cfcfee29fd081ull}, /* 253 */
    {0xd9dfb2a33dcc6cd0ull, 0x1a94b9ffe8712a54ull}, /* 254 */
    {0xefa16c1fc306c197ull, 0x500cba3aab7bb130ull}, /* 255 */
    {0xbd6121ad56729dc4ull, 0xb77d381b92e639adull}, /* 256 */
    {0x37bbc46694970469ull, 0x486dc86c5d5c20a9ull}, /* 257 */
    {0xeebae6ad3830e800ull, 0xdb27db89d4a2a6c8ull}, /* 258 */
    {0x684a6b97b6b0ac27ull, 0x91534a0cb8d2b283ull}, /* 259 */
    {0x04183f18c5bb63b7ull, 0xea598e5a69fc2461ull}, /* 260 */
    {0x8fdcf2bd589c7ca0ull, 0xff8f11caae944731ull}, /* 263 */
    {0x2559ba9e0e35b891ull, 0x5de62a6b0418c077ull}, /* 264 */
    {0x090032e09079f6feull, 0x5439e9f2b5569dd8ull}, /* 265 */
    {0xfda9bea1d416f987ull, 0x61a0f57149b92388ull}, /* 266 */
    {0xdb4399e43a1c19deull, 0x7c85024a25967e75ull}, /* 267 */
    {0xf93024c990fa5beeull, 0xfc2def19a29235eeull}, /* 268 */
    {0x81641535832fbd74ull, 0xebbdab4fcaae4c9aull}, /* 269 */
    {0xc5d7b9cd1ca9d5deull, 0xb1e47556569199c3ull}, /* 270 */
    {0x14a504b2366c4081ull, 0x7c4ccea8f85f9eafull}, /* 271 */
    {0xf3482f1c2bba4f6full, 0x583c180ad20632d7ull}, /* 272 */
    {0x4b82320cc5293143ull, 0x91ed6b03273c13c6ull}, /* 274 */
    {0xf5ccdb992ca0bfd0ull, 0xa42b01ff4e15c714ull}, /* 275 */
    {0x7859cdc26928ce2dull, 0xf50ea1fb9a705d46ull}, /* 276 */
    {0xb961de72c18edf77ull, 0xad6c7ef92bd5d213ull}, /* 277 */
    {0x384976e3228fb145ull, 0x9f9b1a7a4841ddc6ull}, /* 278 */
    {0xef09b242b682b9a9ull, 0x007664933954b154ull}, /* 279 */
    {0x1e24e10baa8f013aull, 0xf7ea9d3860b2ea81ull}, /* 280 */
    {0x3cbd42c50f146e14ull, 0x79ba11e014ba3b6full}, /* 281 */
    {0x61e7a0a5901b7f5cull, 0xdebb26b3ecdd1e10ull}, /* 282 */
    {0x87b4c6dc5b0f23aeull, 0x9f121eb4f4020ab2ull}, /* 283 */
    {0x2d3ad15fd56bcbc0ull, 0x368d623e298d70f6ull}, /* 286 */
    {0x812159b63354bdf5ull, 0x93ab0629af378128ull}, /* 289 */
};

static const weapon_image weapon_images[WEAPON_IMAGES] = {
    {0x77cb0c4du, 0, 0x1594e53ea8ac7d61ull}, /* 10 */
    {0x2dc278d6u, 0, 0xd2384d96d1bcce0dull}, /* 11 */
    {0x9fdf45fcu, 0, 0xb4ffa0a94152fa55ull}, /* 12 */
    {0x90b5d44cu, 0, 0xa214196a68dba913ull}, /* 13 */
    {0x99099ecdu, 0, 0xb3e52eb86c1ce4b4ull}, /* 14 */
    {0x65dcf7a5u, 0, 0x405eb52eb289f993ull}, /* 28 */
    {0x13b12163u, 0, 0x2fceffb2310f5badull}, /* 29 */
    {0x75086b75u, 0, 0xb2d6997eba7d0625ull}, /* 31 */
    {0xcce1ea26u, 0, 0x9417c3fd560c702eull}, /* 32 */
    {0x81f9d8a3u, 0, 0xa3f4506d4b50ce39ull}, /* 33 */
    {0xc2053771u, 0, 0x45bdb927943642cbull}, /* 34 */
    {0x9f870712u, 0, 0xfb03b9530fe97961ull}, /* 36 */
    {0x42e64e68u, 0, 0x25f7e15bb92e4f4aull}, /* 37 */
    {0x0365e128u, 0, 0xaa8c63a1d6f91095ull}, /* 38 */
    {0xee655336u, 1, 0x51dae9904314692full}, /* 39 */
    {0xdb21ac8cu, 1, 0x8628420cd1ce12aeull}, /* 40 */
    {0xdcb2c88fu, 1, 0x58035b3fa0d36b6cull}, /* 41 */
    {0x69f8257cu, 1, 0x77ac16ef09d0a08dull}, /* 42 */
    {0xa219cc0bu, 1, 0xb18fed5d509cf737ull}, /* 43 */
    {0x28950c71u, 0, 0x35033db14f5a016eull}, /* 44 */
    {0x252aa32cu, 0, 0x0fffd4b6d3a371d3ull}, /* 45 */
    {0xe5a93a13u, 0, 0xc7ea9bc5d7eee228ull}, /* 46 */
    {0x809294a5u, 1, 0x3cdb1bd346bbf5d1ull}, /* 48 */
    {0xdf1f5308u, 1, 0xf608ba391808452dull}, /* 49 */
    {0xd5dc4865u, 1, 0x29f45d1ca0261d0dull}, /* 50 */
    {0x63573cfau, 1, 0xd4088950dc370e89ull}, /* 51 */
    {0x62fda717u, 1, 0xa065cbb863a2a541ull}, /* 52 */
    {0x20bee50fu, 1, 0xc52cba11016da743ull}, /* 53 */
    {0xf1c1575au, 1, 0x03245bac152460e1ull}, /* 57 */
    {0x904e93c4u, 1, 0x5a8828d4de5b20c0ull}, /* 58 */
    {0xdf7bba8cu, 1, 0xf35f6d13097b50d3ull}, /* 59 */
    {0xa5dbc466u, 1, 0x2e77f6f96a29ade1ull}, /* 60 */
    {0x02d20b5cu, 1, 0xd8e16398d7a2a2e9ull}, /* 61 */
    {0x69cba836u, 0, 0x1e27bec08c5be4ecull}, /* 66 */
    {0xc619b3f6u, 0, 0x2e7f9e0200d7712full}, /* 67 */
    {0x78fc1023u, 0, 0x319e627b8bab7b85ull}, /* 68 */
    {0x77710c3eu, 0, 0xf94efa1f1fcf19c9ull}, /* 69 */
    {0x24690baau, 0, 0xf539eda79b4ba5cdull}, /* 70 */
    {0x3d2b5e55u, 0, 0x1c0632d580f7cd0aull}, /* 71 */
    {0x6d9bb970u, 0, 0x448c1ada49161f3full}, /* 72 */
    {0x3841e9aeu, 0, 0x5a449e40013e8227ull}, /* 73 */
    {0xe0c9bf6cu, 0, 0x86abb31fd9dfdb9aull}, /* 74 */
    {0x2600a487u, 0, 0x806f4ae05a557b93ull}, /* 75 */
    {0xe0f3baf0u, 0, 0xc2f28d82ad38abdcull}, /* 76 */
    {0x1808b7e2u, 0, 0x8743c86cda6ad42eull}, /* 77 */
    {0x19849d5cu, 0, 0x3049c80da0ce7e14ull}, /* 78 */
    {0x25c3e55bu, 0, 0x3b4b26e757c11c38ull}, /* 79 */
    {0x785b75a9u, 0, 0x36f17a57a308011eull}, /* 83 */
    {0xa1af081fu, 0, 0x4705f9a4f47d3414ull}, /* 84 */
    {0xfe6c6c73u, 0, 0x2174427a56ff6bcaull}, /* 85 */
    {0x681af4eeu, 0, 0x553321006931913bull}, /* 86 */
    {0xbd241ca3u, 1, 0x875c789bc2a45658ull}, /* 87 */
    {0x4b741db7u, 1, 0x3b613984b5a78fafull}, /* 88 */
    {0x056ab8bdu, 1, 0x3ac59655b6ae8fe2ull}, /* 89 */
    {0x2cb4fdbeu, 1, 0xa35cf169267ca5ecull}, /* 90 */
    {0xf71eaf88u, 0, 0x457d00b6159906d2ull}, /* 91 */
    {0x19b78236u, 1, 0x1f3b3ea39307fd58ull}, /* 92 */
    {0x0b7318b4u, 0, 0xddf9fcaab86696a1ull}, /* 93 */
    {0x359273abu, 0, 0x006ddff2bb2b41f2ull}, /* 94 */
    {0xd5ac2328u, 1, 0x898ed811d69dca6cull}, /* 95 */
    {0xabaab924u, 0, 0x149f71498d2a65e0ull}, /* 96 */
    {0xda6ea1ddu, 0, 0xeaec6451d9e57175ull}, /* 97 */
    {0x26ce0483u, 0, 0xde55216be51cac80ull}, /* 98 */
    {0x1ef1556bu, 0, 0x40ea16fc1e663a24ull}, /* 99 */
    {0xcf9294b8u, 1, 0xc3699cb10f752c89ull}, /* 100 */
    {0x19cce48bu, 1, 0xa263f3d7b0fc30fdull}, /* 101 */
    {0xe973717cu, 1, 0x5db88ed5a78fce29ull}, /* 102 */
    {0x7067e7a7u, 1, 0x9fd46b264fa6fa8dull}, /* 104 */
    {0x39e0c0cdu, 1, 0x0c1172252ab59c12ull}, /* 105 */
    {0xd0f2f2e7u, 1, 0x97e2f0503a9f91deull}, /* 106 */
    {0x0a79c7ccu, 0, 0x5a431e2067ca6d95ull}, /* 107 */
    {0xe7085172u, 1, 0xc4bd3e5e103c3920ull}, /* 108 */
    {0x018f98f8u, 1, 0xc195488543e5143aull}, /* 109 */
    {0xa2719263u, 1, 0xbf0b00687d670c91ull}, /* 110 */
};
