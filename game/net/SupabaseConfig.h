#pragma once
// Configuracao do Supabase (contas do RUFIRE). VAZIA de proposito: o Joao ainda vai criar o projeto.
// Quando criar (passo a passo em docs/supabase.sql), preencher aqui OU no arquivo supabase.txt
// na pasta de dados do app, formato:  url chave_anon
// Exemplo: https://abcdefgh.supabase.co eyJhbGciOi...
// A chave anon/publishable e publica por desenho (protegida pelas politicas RLS do banco).
// NUNCA colocar a chave service_role no jogo.
namespace br {
constexpr const char* kSupabaseUrl = "";
constexpr const char* kSupabaseAnonKey = "";
}  // namespace br
