#pragma once
// Configuracao do Supabase (contas do RUFIRE). Projeto do Joao criado e SQL rodado (docs/supabase.sql).
// Da para sobrescrever pelo arquivo supabase.txt
// na pasta de dados do app, formato:  url chave_anon
// Exemplo: https://abcdefgh.supabase.co eyJhbGciOi...
// A chave anon/publishable e publica por desenho (protegida pelas politicas RLS do banco).
// NUNCA colocar a chave service_role no jogo.
namespace br {
constexpr const char* kSupabaseUrl = "https://qeyesnmzyxyjdnnaryyc.supabase.co";
constexpr const char* kSupabaseAnonKey = "sb_publishable_egTBotHo0XknrDh5GOwwFg_Pxb-1MM9";
}  // namespace br
