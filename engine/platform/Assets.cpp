#include "platform/Assets.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include "core/Log.h"
#ifdef __ANDROID__
#include <android/asset_manager.h>
#endif

namespace br {
namespace assets {

namespace {
#ifdef __ANDROID__
AAssetManager* g_mgr = nullptr;
#endif
}

void setAndroidManager(void* mgr) {
#ifdef __ANDROID__
    g_mgr = static_cast<AAssetManager*>(mgr);
#else
    (void)mgr;
#endif
}

bool read(const char* name, std::vector<uint8_t>& out) {
    out.clear();
#ifdef __ANDROID__
    if (!g_mgr) { LOGE("Assets: AAssetManager nao configurado"); return false; }
    AAsset* a = AAssetManager_open(g_mgr, name, AASSET_MODE_BUFFER);
    if (!a) { LOGE("Assets: arquivo nao encontrado: %s", name); return false; }
    const off_t len = AAsset_getLength(a);
    out.resize(size_t(len));
    const int got = AAsset_read(a, out.data(), size_t(len));
    AAsset_close(a);
    return got == int(len);
#else
    const char* dir = std::getenv("BR_ASSETS");
    std::string path = std::string(dir ? dir : "android/app/src/main/assets/") + (dir ? "/" : "") + name;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) { LOGE("Assets: arquivo nao encontrado: %s", path.c_str()); return false; }
    std::fseek(f, 0, SEEK_END);
    long len = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    out.resize(size_t(len));
    size_t got = std::fread(out.data(), 1, size_t(len), f);
    std::fclose(f);
    return got == size_t(len);
#endif
}

}  // namespace assets
}  // namespace br
