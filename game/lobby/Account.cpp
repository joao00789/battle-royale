#include "lobby/Account.h"
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <thread>
#include "core/Assets.h"
#include "core/Log.h"
#include "net/SupabaseConfig.h"
#ifdef __ANDROID__
#include <jni.h>
#endif

namespace br {
namespace {

struct Config { std::string url, key; };
Config loadConfig() {
    Config c{kSupabaseUrl, kSupabaseAnonKey};
    FILE* f = std::fopen(assets::writablePath("supabase.txt").c_str(), "r");
    if (f) {
        char u[256] = {0}, k[512] = {0};
        if (std::fscanf(f, "%255s %511s", u, k) == 2) { c.url = u; c.key = k; }
        std::fclose(f);
    }
    while (!c.url.empty() && c.url.back() == '/') c.url.pop_back();
    return c;
}

std::string jsonEscape(const std::string& s) {
    std::string o;
    for (char ch : s) { if (ch == '"' || ch == '\\') o += '\\'; if (ch >= 0x20) o += ch; }
    return o;
}
// extrai "campo":"valor" simples do JSON de resposta (sem parser completo)
std::string jsonField(const std::string& j, const std::string& field) {
    std::string pat = "\"" + field + "\"";
    size_t p = j.find(pat);
    if (p == std::string::npos) return "";
    p = j.find(':', p + pat.size());
    if (p == std::string::npos) return "";
    p = j.find('"', p);
    if (p == std::string::npos) return "";
    size_t e = j.find('"', p + 1);
    return e == std::string::npos ? "" : j.substr(p + 1, e - p - 1);
}

#ifdef __ANDROID__
JavaVM* g_vm = nullptr;
jobject g_activity = nullptr;   // referencia global

// POST HTTPS via HttpURLConnection (JNI). Roda em thread separada. Devolve corpo ou "" em erro.
std::string httpsPost(const std::string& url, const std::string& apiKey, const std::string& bearer, const std::string& body) {
    if (!g_vm) return "";
    JNIEnv* env = nullptr;
    bool attached = false;
    if (g_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        if (g_vm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return "";
        attached = true;
    }
    std::string out;
    auto cls = [&](const char* n) { return env->FindClass(n); };
    jclass urlCls = cls("java/net/URL");
    jmethodID urlCtor = env->GetMethodID(urlCls, "<init>", "(Ljava/lang/String;)V");
    jstring jurl = env->NewStringUTF(url.c_str());
    jobject urlObj = env->NewObject(urlCls, urlCtor, jurl);
    jmethodID openConn = env->GetMethodID(urlCls, "openConnection", "()Ljava/net/URLConnection;");
    jobject conn = urlObj ? env->CallObjectMethod(urlObj, openConn) : nullptr;
    if (conn) {
        jclass connCls = env->GetObjectClass(conn);
        auto callStr = [&](const char* m, const std::string& v) {
            jmethodID mid = env->GetMethodID(connCls, m, "(Ljava/lang/String;)V");
            if (mid) { jstring s = env->NewStringUTF(v.c_str()); env->CallVoidMethod(conn, mid, s); env->DeleteLocalRef(s); }
        };
        auto header = [&](const std::string& k, const std::string& v) {
            jmethodID mid = env->GetMethodID(connCls, "setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
            if (mid) { jstring a = env->NewStringUTF(k.c_str()), b = env->NewStringUTF(v.c_str()); env->CallVoidMethod(conn, mid, a, b); env->DeleteLocalRef(a); env->DeleteLocalRef(b); }
        };
        callStr("setRequestMethod", "POST");
        jmethodID setDoOut = env->GetMethodID(connCls, "setDoOutput", "(Z)V");
        if (setDoOut) env->CallVoidMethod(conn, setDoOut, JNI_TRUE);
        jmethodID setTimeout = env->GetMethodID(connCls, "setConnectTimeout", "(I)V");
        if (setTimeout) env->CallVoidMethod(conn, setTimeout, 8000);
        jmethodID setReadTimeout = env->GetMethodID(connCls, "setReadTimeout", "(I)V");
        if (setReadTimeout) env->CallVoidMethod(conn, setReadTimeout, 8000);
        header("apikey", apiKey);
        header("Authorization", "Bearer " + bearer);
        header("Content-Type", "application/json");
        header("Prefer", "return=representation");
        jmethodID getOut = env->GetMethodID(connCls, "getOutputStream", "()Ljava/io/OutputStream;");
        jobject os = getOut ? env->CallObjectMethod(conn, getOut) : nullptr;
        if (os) {
            jclass osCls = env->GetObjectClass(os);
            jmethodID write = env->GetMethodID(osCls, "write", "([B)V");
            jbyteArray arr = env->NewByteArray(jsize(body.size()));
            env->SetByteArrayRegion(arr, 0, jsize(body.size()), reinterpret_cast<const jbyte*>(body.data()));
            if (write) env->CallVoidMethod(os, write, arr);
            jmethodID closeM = env->GetMethodID(osCls, "close", "()V");
            if (closeM) env->CallVoidMethod(os, closeM);
            env->DeleteLocalRef(arr);
        }
        jmethodID getIn = env->GetMethodID(connCls, "getInputStream", "()Ljava/io/InputStream;");
        jobject is = getIn ? env->CallObjectMethod(conn, getIn) : nullptr;
        if (is && !env->ExceptionCheck()) {
            jclass isCls = env->GetObjectClass(is);
            jmethodID read = env->GetMethodID(isCls, "read", "([B)I");
            jbyteArray buf = env->NewByteArray(4096);
            while (read) {
                jint n = env->CallIntMethod(is, read, buf);
                if (n <= 0) break;
                jbyte tmp[4096];
                env->GetByteArrayRegion(buf, 0, n, tmp);
                out.append(reinterpret_cast<const char*>(tmp), size_t(n));
                if (out.size() > 65536) break;
            }
            env->DeleteLocalRef(buf);
        }
    }
    if (env->ExceptionCheck()) { env->ExceptionClear(); out.clear(); }
    if (attached) g_vm->DetachCurrentThread();
    return out;
}

bool openBrowser(const std::string& url) {
    if (!g_vm || !g_activity) return false;
    JNIEnv* env = nullptr;
    if (g_vm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return false;
    bool ok = false;
    jclass uriCls = env->FindClass("android/net/Uri");
    jmethodID parse = env->GetStaticMethodID(uriCls, "parse", "(Ljava/lang/String;)Landroid/net/Uri;");
    jstring jurl = env->NewStringUTF(url.c_str());
    jobject uri = parse ? env->CallStaticObjectMethod(uriCls, parse, jurl) : nullptr;
    jclass intentCls = env->FindClass("android/content/Intent");
    jfieldID viewF = env->GetStaticFieldID(intentCls, "ACTION_VIEW", "Ljava/lang/String;");
    jobject action = viewF ? env->GetStaticObjectField(intentCls, viewF) : nullptr;
    jmethodID intentCtor = env->GetMethodID(intentCls, "<init>", "(Ljava/lang/String;Landroid/net/Uri;)V");
    jobject intent = (uri && action && intentCtor) ? env->NewObject(intentCls, intentCtor, action, uri) : nullptr;
    if (intent) {
        jclass actCls = env->GetObjectClass(g_activity);
        jmethodID start = env->GetMethodID(actCls, "startActivity", "(Landroid/content/Intent;)V");
        if (start) { env->CallVoidMethod(g_activity, start, intent); ok = !env->ExceptionCheck(); }
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    g_vm->DetachCurrentThread();
    return ok;
}
#else
std::string httpsPost(const std::string&, const std::string&, const std::string&, const std::string&) { return ""; }
bool openBrowser(const std::string&) { return false; }
#endif

struct Pending { bool done = false, ok = false; std::string id; };
std::mutex g_mu;
Pending g_pending;

std::string makeLocalId() {
    std::srand(unsigned(std::time(nullptr)) ^ unsigned(std::rand()));
    char b[32];
    std::snprintf(b, sizeof b, "local-%08x%04x", unsigned(std::rand()), unsigned(std::rand() & 0xFFFF));
    return b;
}
}  // namespace

void Account::setJavaVm(void* vm, void* activity) {
#ifdef __ANDROID__
    g_vm = static_cast<JavaVM*>(vm);
    if (g_vm && activity) {
        JNIEnv* env = nullptr;
        if (g_vm->AttachCurrentThread(&env, nullptr) == JNI_OK && env) {
            if (g_activity) env->DeleteGlobalRef(g_activity);
            g_activity = env->NewGlobalRef(static_cast<jobject>(activity));
            g_vm->DetachCurrentThread();
        }
    }
#else
    (void)vm; (void)activity;
#endif
}

bool Account::supabaseConfigured() const { Config c = loadConfig(); return !c.url.empty() && !c.key.empty(); }

void Account::ensure(Profile& prof) {
    if (prof.accountKind == 2 && !prof.guestId.empty()) { state_ = kGoogle; return; }
    if (prof.accountKind == 1 && !prof.guestId.empty() && prof.guestId.rfind("local-", 0) != 0) { state_ = kGuest; return; }
    {   // resultado da thread de criacao no Supabase
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_pending.done) {
            if (g_pending.ok && !g_pending.id.empty()) {
                prof.guestId = g_pending.id;      // ID gerado no banco (Supabase)
                prof.accountKind = 1;
                prof.save();
                state_ = kGuest;
                LOGI("Conta convidada criada no Supabase");
            } else state_ = kFailed;
            g_pending = Pending{};
            return;
        }
    }
    if (prof.guestId.empty()) { prof.guestId = makeLocalId(); prof.accountKind = 0; prof.save(); }
    Config cfg = loadConfig();
    if (cfg.url.empty() || cfg.key.empty()) { state_ = kLocalTemp; return; }   // sem config: fallback local temporario
    if (tried_) return;
    tried_ = true;
    state_ = kCreating;
    std::string name = prof.name;
    std::thread([cfg, name]() {
        Pending res; res.done = true;
        // 1) conta anonima (convidado) no Supabase Auth: o banco gera o UUID
        std::string r1 = httpsPost(cfg.url + "/auth/v1/signup", cfg.key, cfg.key, "{\"data\":{\"guest\":true}}");
        std::string token = jsonField(r1, "access_token");
        std::string uid = jsonField(r1, "id");
        if (!token.empty() && !uid.empty()) {
            // 2) linha em public.players com o mesmo ID (RLS: so a propria linha)
            std::string body = "{\"id\":\"" + uid + "\",\"name\":\"" + jsonEscape(name) + "\"}";
            std::string r2 = httpsPost(cfg.url + "/rest/v1/players", cfg.key, token, body);
            std::string pid = jsonField(r2, "id");
            res.ok = true;
            res.id = pid.empty() ? uid : pid;
        }
        std::lock_guard<std::mutex> lk(g_mu);
        g_pending = res;
    }).detach();
}

std::string Account::statusText(const Profile& prof) const {
    switch (state_) {
        case kCreating: return "Criando conta convidada no servidor...";
        case kGuest: return "Conta convidada (ID no servidor)";
        case kGoogle: return prof.googleEmail.empty() ? "Conta vinculada ao Google" : "Google: " + prof.googleEmail;
        case kFailed: return "Falha ao criar conta no servidor (ID local temporário)";
        default: return "ID local temporário (Supabase não configurado)";
    }
}

bool Account::beginGoogleLink(Profile& prof, std::string& err) {
    Config cfg = loadConfig();
    if (cfg.url.empty() || cfg.key.empty()) { err = "Supabase ainda não configurado (ver docs/supabase.sql)"; return false; }
    if (prof.accountKind == 0) { err = "Crie a conta convidada primeiro"; return false; }
    // OAuth do Supabase Auth com provedor Google. O retorno volta por rufire://auth (manifest).
    // O vinculo final (linkIdentity) usa a sessao anonima; estrutura pronta, falta ativar o
    // provedor Google no painel + redirect (docs/supabase.sql). Sem isso, o navegador abre e falha la.
    std::string url = cfg.url + "/auth/v1/authorize?provider=google&redirect_to=rufire%3A%2F%2Fauth";
    if (!openBrowser(url)) { err = "Não consegui abrir o navegador"; return false; }
    return true;
}

}  // namespace br
