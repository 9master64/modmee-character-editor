// Runs once in a fresh disposable directory. Load only our built plugins,
// never the game, a runner, or a module from the optional test pack.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <windows.h>
#include "vise_compat.hpp"
namespace fs=std::filesystem;
int subscriptions=0;
bool hooks=false;
vise_host_api_v1 host(unsigned minor){
    vise_host_api_v1 api{};
    api.abi_major=1;
    api.abi_minor=uint16_t(minor);
    api.size=minor==1 ? 88 : sizeof(api);
    api.query_capability=[](void*,vise_str_view_t name,int32_t* value) {
        auto s=std::string_view(name.data,name.len);
        *value=s=="script_tick"||s=="natives"||(s=="hooks"&&hooks);
        return VISE_OK;
    };
    api.register_tick=[](void*,vise_tick_fn fn,void*,vise_handle_t* h) {
        assert(fn && subscriptions==0);++subscriptions;*h={1,1};return VISE_OK;
    };
    api.unregister_tick=[](void*,vise_handle_t h) {
        assert(h.id==1 && subscriptions==1);--subscriptions;return VISE_OK;
    };
    api.invoke_native=[](void*,uint64_t,vise_native_ctx_v1*){return VISE_ERR_NOT_SUPPORTED;};
    return api;
}
struct Plugin {
    HMODULE lib;
    vise_plugin_entry_fn init;
    vise_plugin_shutdown_fn shutdown;
    Plugin(const fs::path& path) {
        lib=LoadLibraryW(path.c_str());
        assert(lib);
        init=reinterpret_cast<vise_plugin_entry_fn>(GetProcAddress(lib,"vise_plugin_init"));
        shutdown=reinterpret_cast<vise_plugin_shutdown_fn>(GetProcAddress(lib,"vise_plugin_shutdown"));
        assert(init&&shutdown);
    }
    ~Plugin(){FreeLibrary(lib);}
};
int wmain(int argc,wchar_t** argv){
    static_assert(VISE_ABI_MINOR>=6);
    using namespace modmee::compat;
    const auto build=fs::absolute(argv[0]).parent_path();
    const auto root=fs::current_path()/"test-lmb";
    assert(fs::create_directory(root));
    const auto dir=root/"bin/vise/plugins";
    fs::create_directories(dir/"modmee_core");
    fs::copy_file(build/"modmee.asi",dir/"modmee.asi");
    fs::copy_file(build/"modmee_core.dll",dir/"modmee_core/modmee_core.dll");
    auto old=host(1),current=host(VISE_ABI_MINOR);
    printf("Testing simulated VISE hosts 1.1 and 1.%u (%u bytes)\n", unsigned(current.abi_minor), current.size);
    assert(vise::Host(&old).check()!=VISE_OK);
    assert(editor(&old)==VISE_OK && !models(&old));
    auto truncated=current;
    truncated.size=88;
    hooks=true;
    assert(!models(&truncated)&&models(&current));
    hooks=false;
    vise_plugin_info_v1 info{};
    {
        Plugin plugin(dir/"modmee.asi");
        auto bad=old;
        bad.size=87;
        assert(plugin.init(&bad,&info)==VISE_ERR_ABI_MISMATCH);
        bad=old;bad.abi_major=2;
        assert(plugin.init(&bad,&info)==VISE_ERR_ABI_MISMATCH);
        bad=old;bad.invoke_native=nullptr;
        assert(plugin.init(&bad,&info)==VISE_ERR_NOT_SUPPORTED);
        bad=old;bad.query_capability=nullptr;
        assert(plugin.init(&bad,&info)==VISE_ERR_NOT_SUPPORTED);
        assert(!subscriptions);
        for(auto api:{&old,&current}){
            assert(plugin.init(api,&info)==VISE_OK && subscriptions==1);
            assert(info.abi_minor==1 && info.abi_major==1);
            plugin.shutdown(api);
            assert(!subscriptions);
        }
        assert(fs::is_regular_file(dir/"modmee.log"));
    }
    puts("PASS loader at bin/vise/plugins on simulated ABI 1.1 and modern host, refused four invalid hosts");
    fs::copy_file(build/"character.bin",dir/"modmee_character_2.asi");
    Plugin character(dir/"modmee_character_2.asi");
    assert(character.init(&old,&info)==VISE_ERR_NOT_SUPPORTED);
    assert(character.init(&current,&info)==VISE_ERR_NOT_SUPPORTED);
    hooks=true;
    assert(character.init(&current,&info)==VISE_ERR_NOT_FOUND);
    puts("PASS custom models require hooks and a complete slot");
    if(argc==2){
        const auto slot=dir/"modmee_characters/2";
        fs::create_directories(slot);
        fs::copy_file(fs::path(argv[1])/"custom.txt",slot/"custom.txt");
        fs::copy(fs::path(argv[1])/"kits",slot/"kits",fs::copy_options::recursive);
        assert(character.init(&current,&info)==VISE_ERR_NOT_FOUND);
        fs::copy_file(fs::path(argv[1])/"modmee_people.txt",slot/"modmee_people.txt");
        assert(character.init(&current,&info)==VISE_OK);
        character.shutdown(&current);
        puts("PASS slot 2 initialization with built character module, three mesh digests and required catalogue");
    }
}
