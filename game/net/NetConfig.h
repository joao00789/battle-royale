#pragma once
#include <string>

namespace br {

// Endereco do servidor online. Padrao: servidor publico do RUFIRE via tunel playit.gg
// (aponta pro servidor rodando no celular do Joao; precisa estar ligado pra ONLINE funcionar).
// O arquivo "server.txt" na pasta de dados do app ("host porta" numa linha), se existir, sobrescreve o padrao.
constexpr const char* kDefaultHost = "psychic-vaseline.tun.ply.gg";
constexpr int kDefaultPort = 25099;

struct ServerAddress { std::string host = kDefaultHost; int port = kDefaultPort; };
ServerAddress loadServerAddress();

}  // namespace br
