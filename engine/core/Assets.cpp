#include "core/Assets.h"
#include <cstdio>
#include "core/Log.h"
#ifdef __ANDROID__
#include <android/asset_manager.h>
#endif

namespace br {
namespace assets {

namespace {
void* g_manager = nullptr;
std::string g_root = ".";
std::string g_writable = ".";
}  // namespace

void setAndroidManager(void* m) { g_manager = m; }
void setRootDir(const std::string& dir) { g_root = dir; }
void setWritableDir(const std::string& dir) { g_writable = dir; }
std::string writablePath(const char* name) { return g_writable + "/" + name; }

bool read(const char* path, std::vector<uint8_t>& out) {
    out.clear();
#ifdef __ANDROID__
    if (g_manager) {
        AAsset* a = AAssetManager_open(static_cast<AAssetManager*>(g_manager), path, AASSET_MODE_STREAMING);
        if (!a) { LOGE("Asset nao encontrado: %s", path); return false; }
        off_t len = AAsset_getLength(a);
        out.resize(size_t(len));
        size_t got = 0;
        while (got < out.size()) {
            int n = AAsset_read(a, out.data() + got, out.size() - got);
            if (n <= 0) break;
            got += size_t(n);
        }
        AAsset_close(a);
        if (got != out.size()) { LOGE("Asset incompleto: %s", path); out.clear(); return false; }
        return true;
    }
#endif
    std::string full = g_root + "/" + path;
    FILE* f = std::fopen(full.c_str(), "rb");
    if (!f) { LOGE("Arquivo nao encontrado: %s", full.c_str()); return false; }
    std::fseek(f, 0, SEEK_END);
    long len = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    out.resize(size_t(len > 0 ? len : 0));
    size_t got = out.empty() ? 0 : std::fread(out.data(), 1, out.size(), f);
    std::fclose(f);
    if (got != out.size()) { out.clear(); return false; }
    return true;
}

}  // namespace assets
}  // namespace br
