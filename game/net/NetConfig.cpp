#include "net/NetConfig.h"
#include <cstdio>
#include "core/Assets.h"

namespace br {

ServerAddress loadServerAddress() {
    ServerAddress a;
    FILE* f = std::fopen(assets::writablePath("server.txt").c_str(), "r");
    if (!f) return a;
    char host[128] = {0}; int port = 0;
    if (std::fscanf(f, "%127s %d", host, &port) >= 1 && host[0]) {
        a.host = host;
        if (port > 0 && port < 65536) a.port = port;
    }
    std::fclose(f);
    return a;
}

}  // namespace br
