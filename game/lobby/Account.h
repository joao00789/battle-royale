#pragma once
#include <string>
#include "lobby/Profile.h"

namespace br {

// Camada de contas do RUFIRE.
// - Convidado: conta anonima no Supabase Auth; o ID oficial (UUID) e gerado NO BANCO
//   (auth.users + tabela public.players, ver docs/supabase.sql) e salvo no aparelho depois.
// - Google: login via Supabase Auth (OAuth) vinculando a conta convidada (linkIdentity),
//   para nao perder progresso/patente. Requer provedor Google ativado no painel.
// - Sem URL/chave configuradas: ID local TEMPORARIO claramente marcado ("local-..."),
//   trocado pelo ID do Supabase assim que a config existir e a criacao der certo.
class Account {
public:
    enum State { kLocalTemp = 0, kCreating, kGuest, kGoogle, kFailed };
    // chamar no boot e todo quadro no lobby (aplica resultado da thread de rede)
    void ensure(Profile& prof);
    State state() const { return state_; }
    std::string statusText(const Profile& prof) const;
    bool supabaseConfigured() const;
    // inicia o vinculo com Google; devolve false + motivo em err se ainda nao da (sem config)
    bool beginGoogleLink(Profile& prof, std::string& err);
    static void setJavaVm(void* vm, void* activity);   // Android: ponte JNI p/ HTTPS e abrir navegador

private:
    State state_ = kLocalTemp;
    bool tried_ = false;
};

}  // namespace br
