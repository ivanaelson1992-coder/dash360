#include "dash.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace dash {
namespace {

std::string Minusculo(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

bool EhHex8(const std::string& s) {
    if (s.size() != 8) return false;
    for (char c : s) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

}  // namespace

std::string NomeBonito(const std::string& caminho) {
    fs::path p(caminho);
    std::string nome = p.stem().string();
    if (Minusculo(nome) == "default" && p.has_parent_path()) {
        nome = p.parent_path().filename().string();
    }
    for (char& c : nome) {
        if (c == '_' || c == '-' || c == '.') c = ' ';
    }
    // Tira espacos repetidos e das pontas.
    std::string limpo;
    bool espacoAntes = true;
    for (char c : nome) {
        if (c == ' ') {
            if (!espacoAntes) limpo += c;
            espacoAntes = true;
        } else {
            limpo += c;
            espacoAntes = false;
        }
    }
    while (!limpo.empty() && limpo.back() == ' ') limpo.pop_back();
    if (limpo.empty()) limpo = "Jogo sem nome";
    limpo[0] = static_cast<char>(
        std::toupper(static_cast<unsigned char>(limpo[0])));
    return limpo;
}

std::vector<Jogo> ProcurarJogos(const std::string& pasta) {
    std::vector<Jogo> jogos;
    std::error_code ec;
    if (!fs::is_directory(pasta, ec)) return jogos;

    for (auto it = fs::recursive_directory_iterator(pasta, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        const fs::path p = it->path();
        if (!it->is_regular_file(ec)) continue;
        const std::string ext = Minusculo(p.extension().string());
        const std::string arquivo = Minusculo(p.filename().string());

        std::string tipo;
        if (ext == ".xex") {
            // So o default.xex conta como jogo; outros .xex sao pecas dele.
            if (arquivo != "default.xex") continue;
            tipo = "XEX";
        } else if (ext == ".iso") {
            tipo = "ISO";
        } else if (ext.empty() && p.has_parent_path() &&
                   EhHex8(p.parent_path().filename().string())) {
            tipo = "GOD";  // Content/0000000000000000/<titleid>/00007000/...
        } else {
            continue;
        }
        jogos.push_back(Jogo{NomeBonito(p.string()), p.string(), tipo, false});
    }

    std::sort(jogos.begin(), jogos.end(), [](const Jogo& a, const Jogo& b) {
        return Minusculo(a.nome) < Minusculo(b.nome);
    });
    // Sem duplicado do mesmo caminho.
    jogos.erase(std::unique(jogos.begin(), jogos.end(),
                            [](const Jogo& a, const Jogo& b) {
                                return a.caminho == b.caminho;
                            }),
                jogos.end());
    return jogos;
}

std::vector<std::string> LerFavoritos(const std::string& arquivo) {
    std::vector<std::string> lista;
    std::ifstream in(arquivo);
    std::string linha;
    while (std::getline(in, linha)) {
        if (!linha.empty() && linha.back() == '\r') linha.pop_back();
        if (!linha.empty()) lista.push_back(linha);
    }
    return lista;
}

bool SalvarFavoritos(const std::string& arquivo,
                     const std::vector<Jogo>& jogos) {
    std::ofstream out(arquivo, std::ios::trunc);
    if (!out) return false;
    for (const Jogo& j : jogos) {
        if (j.favorito) out << j.caminho << "\n";
    }
    return static_cast<bool>(out);
}

void MarcarFavoritos(std::vector<Jogo>& jogos,
                     const std::vector<std::string>& favoritos) {
    for (Jogo& j : jogos) {
        j.favorito = std::find(favoritos.begin(), favoritos.end(),
                               j.caminho) != favoritos.end();
    }
}

Config LerConfig(const std::string& arquivo) {
    Config cfg;
    std::ifstream in(arquivo);
    std::string linha;
    while (std::getline(in, linha)) {
        const size_t igual = linha.find('=');
        if (igual == std::string::npos) continue;
        const std::string chave = linha.substr(0, igual);
        std::string valor = linha.substr(igual + 1);
        if (!valor.empty() && valor.back() == '\r') valor.pop_back();
        if (chave == "perfil") cfg.perfil = valor;
        else if (chave == "idioma") cfg.idioma = valor;
        else if (chave == "tela") cfg.tela = valor;
        else if (chave == "video") cfg.video = valor;
        else if (chave == "tema") cfg.tema = valor;
        else if (chave == "porta_ftp") cfg.portaFtp = std::atoi(valor.c_str());
        else if (chave == "porta_http") cfg.portaHttp = std::atoi(valor.c_str());
        else if (chave == "som_menu") cfg.somMenu = (valor == "1");
        else if (chave == "meta_fps") cfg.metaFps = std::atoi(valor.c_str());
        else if (chave == "modo_desempenho") cfg.modoDesempenho = valor;
        else if (chave == "vsync") cfg.vsync = (valor == "1");
        else if (chave == "resolucao_interna") cfg.resolucaoInterna = valor;
        else if (chave == "frame_pacing") cfg.framePacing = (valor == "1");
        else if (chave == "cache_shaders") cfg.cacheShaders = (valor == "1");
        else if (chave == "mostrar_fps") cfg.mostrarFps = (valor == "1");
        else if (chave == "dlss5_nativo") cfg.dlss5Nativo = (valor == "1");
        else if (chave == "loja_instalados") cfg.lojaInstalados = valor;
    }
    if (cfg.portaFtp <= 0 || cfg.portaFtp > 65535) cfg.portaFtp = 21;
    if (cfg.portaHttp <= 0 || cfg.portaHttp > 65535) cfg.portaHttp = 80;
    if (cfg.metaFps != 30 && cfg.metaFps != 60 && cfg.metaFps != 120)
        cfg.metaFps = 60;
    // Valores de versões anteriores viram os nomes em português.
    if (cfg.modoDesempenho == "Ultra 60") cfg.modoDesempenho = "Máximo 60";
    if (cfg.modoDesempenho == "Maximo") cfg.modoDesempenho = "Máximo 120";
    if (cfg.idioma == "Portugues") cfg.idioma = "Português (Brasil)";
    return cfg;
}

bool SalvarConfig(const std::string& arquivo, const Config& cfg) {
    std::ofstream out(arquivo, std::ios::trunc);
    if (!out) return false;
    out << "perfil=" << cfg.perfil << "\n"
        << "idioma=" << cfg.idioma << "\n"
        << "tela=" << cfg.tela << "\n"
        << "video=" << cfg.video << "\n"
        << "tema=" << cfg.tema << "\n"
        << "porta_ftp=" << cfg.portaFtp << "\n"
        << "porta_http=" << cfg.portaHttp << "\n"
        << "som_menu=" << (cfg.somMenu ? 1 : 0) << "\n"
        << "meta_fps=" << cfg.metaFps << "\n"
        << "modo_desempenho=" << cfg.modoDesempenho << "\n"
        << "vsync=" << (cfg.vsync ? 1 : 0) << "\n"
        << "resolucao_interna=" << cfg.resolucaoInterna << "\n"
        << "frame_pacing=" << (cfg.framePacing ? 1 : 0) << "\n"
        << "cache_shaders=" << (cfg.cacheShaders ? 1 : 0) << "\n"
        << "mostrar_fps=" << (cfg.mostrarFps ? 1 : 0) << "\n"
        << "dlss5_nativo=" << (cfg.dlss5Nativo ? 1 : 0) << "\n"
        << "loja_instalados=" << cfg.lojaInstalados << "\n";
    return static_cast<bool>(out);
}

int MoverSelecao(int atual, int delta, int total) {
    if (total <= 0) return 0;
    int novo = (atual + delta) % total;
    if (novo < 0) novo += total;
    return novo;
}

unsigned int CorDaCapa(const std::string& nome) {
    // Paleta de capas estilo caixa de jogo, escolhida pelo nome.
    static const unsigned int kCores[] = {
        0x1E6F5C, 0x7A2E2E, 0x274C77, 0x5B3A8E, 0x8A5A12,
        0x14532D, 0x7C2D12, 0x1F3A5F, 0x4A1942, 0x365314,
    };
    unsigned int hash = 2166136261u;
    for (unsigned char c : nome) {
        hash ^= c;
        hash *= 16777619u;
    }
    return kCores[hash % (sizeof(kCores) / sizeof(kCores[0]))];
}

std::vector<SistemaEmulador> SistemasEmuladores() {
    return {
        {"PS2", "PlayStation 2", "PCSX2", {".iso", ".chd", ".cso", ".bin"}},
        {"PS1", "PlayStation 1", "DuckStation", {".bin", ".cue", ".chd", ".iso", ".pbp"}},
        {"SNES", "Super Nintendo", "Snes9x", {".sfc", ".smc", ".zip"}},
        {"WII", "Nintendo Wii", "Dolphin", {".iso", ".wbfs", ".rvz", ".ciso"}},
        {"N64", "Nintendo 64", "Project64", {".z64", ".n64", ".v64", ".zip"}},
    };
}

std::vector<Jogo> ProcurarRoms(const std::string& pasta,
                               const SistemaEmulador& sistema) {
    std::vector<Jogo> roms;
    std::error_code ec;
    if (!fs::is_directory(pasta, ec)) return roms;
    for (auto it = fs::recursive_directory_iterator(pasta, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const std::string ext = Minusculo(it->path().extension().string());
        if (std::find(sistema.extensoes.begin(), sistema.extensoes.end(), ext) ==
            sistema.extensoes.end())
            continue;
        roms.push_back(Jogo{NomeBonito(it->path().string()),
                            it->path().string(), sistema.id, false});
    }
    std::sort(roms.begin(), roms.end(), [](const Jogo& a, const Jogo& b) {
        return Minusculo(a.nome) < Minusculo(b.nome);
    });
    return roms;
}

std::string AcharEmulador(const std::string& pastaEmuladores,
                          const SistemaEmulador& sistema) {
    std::error_code ec;
    fs::path pasta = fs::path(pastaEmuladores) / sistema.id;
    if (!fs::is_directory(pasta, ec)) return "";
    std::string primeiro;
    for (auto& e : fs::directory_iterator(pasta, ec)) {
        if (!e.is_regular_file(ec)) continue;
        if (Minusculo(e.path().extension().string()) != ".exe") continue;
        std::string nome = Minusculo(e.path().filename().string());
        // Prefere o executavel principal, nao desinstalador/atualizador.
        if (nome.find("unins") != std::string::npos ||
            nome.find("update") != std::string::npos)
            continue;
        if (primeiro.empty()) primeiro = e.path().string();
        std::string recomendado = Minusculo(sistema.emulador);
        if (nome.find(recomendado.substr(0, 4)) != std::string::npos)
            return e.path().string();
    }
    return primeiro;
}

std::vector<ItemLoja> CatalogoLoja() {
    return {
        {"tema-ps5", "Tema PS5", "Temas", "Tela inicial igual à do PS5: abas Jogos e Mídia, blocos e perfil no topo"},
        {"tema-azul-ps2", "Tema Azul PS2", "Temas", "Cubos e torres azuis, igual ao menu do PS2"},
        {"tema-verde-xbox", "Tema Verde Xbox", "Temas", "Verde estilo Xbox 360 em toda a tela inicial"},
        {"tema-preto", "Tema Preto", "Temas", "Preto e cinza, discreto para jogar à noite"},
        {"preset-ultra60", "Ajuste pronto Máximo 60 FPS", "Otimização", "Meta de 60 FPS, ritmo de quadros e cache de efeitos ligados"},
        {"preset-equilibrado", "Ajuste pronto Equilibrado", "Otimização", "60 FPS com resolução interna de 720p, leve para computador fraco"},
        {"preset-maximo", "Ajuste pronto Máximo 120 FPS", "Otimização", "Meta de 120 FPS e resolução interna de 1440p"},
        {"plugin-ftp", "Complemento de rede Aurora", "Complementos", "Passar jogos pelo cabo de rede na porta configurada"},
        {"pack-capas", "Pacote de capas coloridas", "Capas", "Capas geradas por jogo na biblioteca e nos emuladores"},
    };
}

bool LojaTem(const Config& cfg, const std::string& id) {
    return ("," + cfg.lojaInstalados + ",").find("," + id + ",") !=
           std::string::npos;
}

void LojaInstalar(Config& cfg, const std::string& id) {
    if (LojaTem(cfg, id)) return;
    if (!cfg.lojaInstalados.empty()) cfg.lojaInstalados += ",";
    cfg.lojaInstalados += id;
}

}  // namespace dash
