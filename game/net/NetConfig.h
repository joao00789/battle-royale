#pragma once
#include <string>

namespace br {

// Endereco do servidor online. Ordem: arquivo "server.txt" na pasta de dados do app ("host porta" numa linha) e, se nao existir,
// os padroes abaixo. Para o seu servidor publico, troque kDefaultHost (ou grave server.txt no aparelho).
constexpr const char* kDefaultHost = "127.0.0.1";   // 127.0.0.1 = servidor rodando no proprio aparelho (Termux) / PC na rede local
constexpr int kDefaultPort = 7777;

struct ServerAddress { std::string host = kDefaultHost; int port = kDefaultPort; };
ServerAddress loadServerAddress();

}  // namespace br
