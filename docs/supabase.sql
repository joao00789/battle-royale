-- =====================================================================
-- RUFIRE - Contas no Supabase (convidado + Google)
-- =====================================================================
-- O QUE O JOAO PRECISA FAZER (uma vez so):
-- 1) Criar conta em supabase.com e um projeto novo (ex.: "rufire"), regiao
--    South America (Sao Paulo) se aparecer. Guardar a senha do banco.
-- 2) No projeto: SQL Editor -> New query -> colar este arquivo inteiro -> Run.
-- 3) Authentication -> Sign In / Providers:
--    a) Ativar "Anonymous sign-ins" (conta convidada; o ID nasce no banco).
--    b) Ativar "Google" (login com Google) - ver passo 5.
-- 4) Project Settings -> API: copiar "Project URL" e a chave "anon public".
--    Colar em game/net/SupabaseConfig.h (ou supabase.txt no aparelho) e
--    gerar nova versao do APK. NUNCA usar a chave service_role no jogo.
-- 5) GOOGLE (para o login com Google):
--    a) console.cloud.google.com -> criar projeto -> APIs e servicos ->
--       Tela de consentimento OAuth (externo, nome RUFIRE).
--    b) Credenciais -> Criar credenciais -> ID do cliente OAuth -> tipo
--       "Aplicativo da Web". Em "URIs de redirecionamento autorizados"
--       colocar: https://SEU-PROJETO.supabase.co/auth/v1/callback
--    c) Copiar Client ID e Client Secret para o Supabase em
--       Authentication -> Providers -> Google e salvar.
--    d) Authentication -> URL Configuration -> Redirect URLs: adicionar
--       rufire://auth  (retorno para o jogo no celular)
-- 6) Pronto: ao abrir o jogo, ele cria a conta convidada sozinho e o ID
--    aparece no Perfil. Vincular o Google mantem o mesmo ID/progresso.
-- =====================================================================

create table if not exists public.players (
  id uuid primary key references auth.users (id) on delete cascade,
  name text not null default 'Jogador RUFIRE',
  phrase text not null default '',
  xp int not null default 0,
  coins int not null default 0,
  diamonds int not null default 0,
  matches int not null default 0,
  kills int not null default 0,
  deaths int not null default 0,
  headshots int not null default 0,
  wins int not null default 0,
  top10 int not null default 0,
  credibility int not null default 100 check (credibility between 0 and 100),
  br_points int not null default 0 check (br_points >= 0),
  cs_points int not null default 0 check (cs_points >= 0),
  season int not null default 1,
  banned_until timestamptz,
  created_at timestamptz not null default now(),
  updated_at timestamptz not null default now()
);

alter table public.players enable row level security;

-- Cada jogador so enxerga/edita a PROPRIA linha (convidado anonimo ou Google).
drop policy if exists "players_select_own" on public.players;
create policy "players_select_own" on public.players
  for select using (auth.uid() = id);

drop policy if exists "players_insert_own" on public.players;
create policy "players_insert_own" on public.players
  for insert with check (auth.uid() = id);

drop policy if exists "players_update_own" on public.players;
create policy "players_update_own" on public.players
  for update using (auth.uid() = id) with check (auth.uid() = id);

-- Historico de partidas ranqueadas (auditoria de patente / anti-cheat).
create table if not exists public.match_results (
  id bigint generated always as identity primary key,
  player_id uuid not null references public.players (id) on delete cascade,
  mode text not null check (mode in ('br', 'cs')),
  placement int,
  kills int not null default 0,
  points int not null default 0,
  created_at timestamptz not null default now()
);
alter table public.match_results enable row level security;
drop policy if exists "results_select_own" on public.match_results;
create policy "results_select_own" on public.match_results
  for select using (auth.uid() = player_id);
drop policy if exists "results_insert_own" on public.match_results;
create policy "results_insert_own" on public.match_results
  for insert with check (auth.uid() = player_id);

-- Banimentos do anti-cheat (servidor do jogo consulta/grava com service_role,
-- nunca pelo cliente). Sem politicas publicas: so service_role acessa.
create table if not exists public.bans (
  player_id uuid primary key,
  reason text not null default '',
  banned_until timestamptz not null,
  created_at timestamptz not null default now()
);
alter table public.bans enable row level security;
