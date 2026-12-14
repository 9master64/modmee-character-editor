constexpr Arm arms[]={
    {"stock","mage",0x304787e5u,"modmee_imp_wc_ab_o_a2d81a7030ef5500_fr1",0xcc2c52b1d8a3cbe5ULL,"mageO.dds",0x06892ff5u,0x2e67967223889f9dULL,0x00000000u},
    {"vest","mage",0x304787e5u,"modmee_imp_wc_ab_o_a2d81a7030ef5500_fr1",0xcc2c52b1d8a3cbe5ULL,"mageO.dds",0x06892ff5u,0xa78721bb49dcbe80ULL,0x00000000u},
    {"chip","mage",0x304787e5u,"modmee_imp_wc_ab_o_a2d81a7030ef5500_fr1",0xcc2c52b1d8a3cbe5ULL,"mageO.dds",0x06892ff5u,0x2e67967223889f9dULL,0x2247d55eu},
    {"A","human",0x34a13b3du,"modmee_imp_wc_ab_a_07b096c30e0d1382_fr1",0xf27cf7fb549981cbULL,"mageA.dds",0x02acd9f7u,0x0000000000000000ULL,0x00000000u},
    {"B","knight",0x43655762u,"modmee_imp_wc_ab_b_d752ad7a7d70f965_fr1",0x036014ffcef19f10ULL,"mageB.dds",0xf9686cc3u,0x0000000000000000ULL,0x00000000u},
    {"O","mage",0x304787e5u,"modmee_imp_wc_ab_o_a2d81a7030ef5500_fr1",0xcc2c52b1d8a3cbe5ULL,"mageO.dds",0x06892ff5u,0x0000000000000000ULL,0x00000000u},
    {"ava-private-ttPF","ava",0xb9db91e2u,"modmee_imp_wc_ava_74d097df3fad12b4_fr1",0x19c9ef7eae9f067bULL,"ava.dds",0xdbffc2d9u,0xf384279da9537130ULL,0x00000000u},
    {"ava","ava",0xb9db91e2u,"modmee_imp_wc_ava_74d097df3fad12b4_fr1",0x19c9ef7eae9f067bULL,"ava.dds",0xdbffc2d9u,0x0000000000000000ULL,0x00000000u},
    {"avastockbc7","ava",0xb9db91e2u,"modmee_imp_wc_ava_74d097df3fad12b4_fr1",0x19c9ef7eae9f067bULL,"ava.dds",0xdbffc2d9u,0xf4840ef42714d070ULL,0x00000000u},
    {"avabars","ava",0xb9db91e2u,"modmee_imp_wc_ava_74d097df3fad12b4_fr1",0x19c9ef7eae9f067bULL,"ava.dds",0xdbffc2d9u,0xb3cea4c5063a8328ULL,0x00000000u},
    {"avaatlas","ava",0xb9db91e2u,"modmee_imp_wc_ava_74d097df3fad12b4_fr1",0x19c9ef7eae9f067bULL,"ava.dds",0xdbffc2d9u,0xd26c8c23528a0358ULL,0x00000000u},
};

Arm batch[]={
    {"ava","arm3",0xf38061e7u,"modmee_imp_wc_i39s_0b920977dfc70507_fr1",0x17a144f1832a2dffULL,"ava.dds",0xdbffc2d9u,0xf384279da9537130ULL,0x00000000u},
    {"ava","arm4",0xf268b5c9u,"modmee_imp_wc_i39s_f7bff4ca2b95abe3_fr1",0x34001e4735b1f8d8ULL,"ava.dds",0xdbffc2d9u,0xf384279da9537130ULL,0x00000000u},
};
constexpr unsigned limit11=sizeof(batch)/sizeof(batch[0]);
unsigned leg11=0;
const Arm& current11(){return batch[leg11];}

struct Profile32 {const char* stem;uint32_t kit;uint64_t mesh[3],keys[5],combined;};
constexpr Profile32 profiles32[]={
{"modmee_imp_wc_i39s_541ec2abc5fd1073_fr1",0x590fa1e4u,{0x37b35c85969d5e4fULL,0x0a177ed68afef3eaULL,0xb1ea23a95f3f8641ULL},{0x3865b0200e96fdb3ULL,0x50e87d9e58a9d1f8ULL,0x5386ee1763f0b0e1ULL,0x704f4fa1884b79d1ULL,0xc04a6bf45c38be2cULL},0x704f4fa1884b79d1ULL},
{"modmee_imp_wc_i39s_d978061736823203_fr1",0x37a05900u,{0x7953ae46efc0c8bfULL,0x2e82cd6821b86c95ULL,0x733f9ce52d384643ULL},{0x0a828ae39e0326abULL,0x2f0661b36b00b8ddULL,0x6238abb4fdd94d3eULL,0x683e27c890fd7fcbULL,0xcd92de5baa4fc03dULL},0xcd92de5baa4fc03dULL},
{"modmee_imp_wc_i39s_847c169fc04424b9_fr1",0xdf1798eeu,{0xd9a2c66f4cd8c81cULL,0x2fee4a9c8d02d511ULL,0xe95be511010a3e5dULL},{0x1b0e4a5ac0a04b01ULL,0x43e8dd191fde3e25ULL,0x8ac3ed362719c9eaULL,0x8b46d4892eba0781ULL,0xa77dd6d3cca47907ULL},0x8b46d4892eba0781ULL},
{"modmee_imp_wc_i39s_65a41b5ad697888a_fr1",0xbca869c8u,{0xa40d26ae695ab39cULL,0xf8f18ad6fdb9929cULL,0x531305e8ef0b48d2ULL},{0x249e4f471258302aULL,0x3f7b7da4f663c880ULL,0x4d7e9e4dc9b0629bULL,0x69c8b0c8b12b4db3ULL,0xbd7b3421674583dbULL},0x3f7b7da4f663c880ULL},
{"modmee_imp_wc_i39s_34125ffc918b98b7_fr1",0x32506004u,{0x05f19368872cc748ULL,0x25b6866fdc9f1748ULL,0x9b0818a63a27ed8eULL},{0x16df98d2a89fba22ULL,0x6ee405a510e7f72eULL,0x73f7a1f730e91d9bULL,0xb014a7f5ff2c2c36ULL,0xfc7c7f0c7bee256dULL},0x73f7a1f730e91d9bULL},
{"modmee_imp_wc_i39s_bf4c7b303d2e6432_fr1",0xb45ff43fu,{0x5996daee4eb160dfULL,0x0dd88981646a1ff2ULL,0x6bfdc543b659f7e9ULL},{0x00621d5ea9735b06ULL,0x7b5dc08fc399c415ULL,0xa6eae86c552bc5d3ULL,0xb851aa62f96c6c27ULL,0xba13a5a618a3521dULL},0x7b5dc08fc399c415ULL},
{"modmee_imp_wc_i39s_cdbe450dd7cd5fe1_fr1",0x98c6e585u,{0x1e8eb7993e63e238ULL,0x6d189fdab1e840e9ULL,0x34000edbe9185374ULL},{0x21468293a62c2258ULL,0x60c2d3f3310c5b02ULL,0xa0fa163d4f40daf4ULL,0xc536895d24c4d914ULL,0xd0bd9ba1b6a08566ULL},0xd0bd9ba1b6a08566ULL},
{"modmee_imp_wc_i39s_74676d26570275c7_fr1",0xc8f4d437u,{0x5cfa332036043066ULL,0x49bdc382539ef5bfULL,0x15e5fa9d34b1bdb0ULL},{0x55c6b13357101e06ULL,0x76e07a0fc10640cbULL,0x84da15ec85d873d3ULL,0xd596fd7b0fd4677eULL,0xd8805cb802c44145ULL},0xd8805cb802c44145ULL},
};
unsigned index32=99;
std::filesystem::path path32;
