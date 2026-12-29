// SuperDash 360 - nucleo da dashboard (sem janela, testavel separado).
// Visual estilo PS2 (Browser / Configuracao do Sistema, cubos e torres),
// funcoes de dashboard de Xbox 360 desbloqueado: biblioteca, favoritos,
// arquivos, rede/portas e configuracao salva.
#pragma once

#include <string>
#include <vector>

namespace dash {

struct Jogo {
    std::string nome;     // nome bonito para mostrar na capa
    std::string caminho;  // caminho do default.xex / .iso / pasta GOD
    std::string tipo;     // "XEX", "ISO" ou "GOD"
    bool favorito = false;
};

struct Config {
    std::string perfil = "Ivanaelson";
    std::string idioma = "Português (Brasil)";
    std::string tela = "16:9";        // 16:9 ou 4:3 (igual ao PS2)
    std::string video = "1080p";      // 480p, 720p ou 1080p
    std::string tema = "PS5";         // PS5, Azul PS2, Verde Xbox, Preto
    int portaFtp = 21;
    int portaHttp = 80;
    bool somMenu = true;
    // Super otimizacao / 60 FPS
    int metaFps = 60;                          // 30, 60 ou 120
    std::string modoDesempenho = "Máximo 60";  // Equilibrado, Máximo 60, Máximo 120
    bool vsync = true;
    std::string resolucaoInterna = "1080p";    // Nativa, 720p, 1080p, 1440p
    bool framePacing = true;                   // ritmo de quadros estavel
    bool cacheShaders = true;
    bool mostrarFps = true;
    bool dlss5Nativo = true;  // DLSS 5 ligado ao instalar (RTX 50 + jogo compativel)
    std::string lojaInstalados;                // ids separados por virgula
};

// Procura jogos numa pasta (e subpastas): default.xex, *.xex, *.iso e
// pastas GOD/Content (arquivo sem extensao dentro de pasta de 8 hex).
std::vector<Jogo> ProcurarJogos(const std::string& pasta);

// Favoritos ficam num arquivo texto simples, um caminho por linha.
std::vector<std::string> LerFavoritos(const std::string& arquivo);
bool SalvarFavoritos(const std::string& arquivo,
                     const std::vector<Jogo>& jogos);
void MarcarFavoritos(std::vector<Jogo>& jogos,
                     const std::vector<std::string>& favoritos);

// Configuracao em chave=valor, para abrir e editar facil.
Config LerConfig(const std::string& arquivo);
bool SalvarConfig(const std::string& arquivo, const Config& cfg);

// Navegacao de menu com volta (do ultimo para o primeiro e vice-versa).
int MoverSelecao(int atual, int delta, int total);

// Cor da capa gerada pelo nome (mesmo jogo = mesma cor sempre).
// Devolve RGB empacotado 0xRRGGBB.
unsigned int CorDaCapa(const std::string& nome);

// ---- Emuladores (PS2, PS1, Super Nintendo, Wii, Nintendo 64) ----
// A dash organiza as ROMs e abre o emulador que o usuario colocar na
// pasta Emuladores/<sistema>/ (ex.: PCSX2, DuckStation, Snes9x,
// Dolphin, Project64). Os nucleos sao projetos separados, nao vem
// embutidos nem com ROMs/BIOS.
struct SistemaEmulador {
    std::string id;          // "PS2", "PS1", "SNES", "WII", "N64"
    std::string nome;        // nome bonito
    std::string emulador;    // emulador recomendado
    std::vector<std::string> extensoes;  // extensoes de ROM aceitas
};
std::vector<SistemaEmulador> SistemasEmuladores();
// Lista ROMs de uma pasta (e subpastas) pelas extensoes do sistema.
std::vector<Jogo> ProcurarRoms(const std::string& pasta,
                               const SistemaEmulador& sistema);
// Acha o .exe do emulador dentro de Emuladores/<id>/ (vazio se nao tem).
std::string AcharEmulador(const std::string& pastaEmuladores,
                          const SistemaEmulador& sistema);

// ---- Loja Aurora (catalogo local da dash) ----
struct ItemLoja {
    std::string id;
    std::string nome;
    std::string categoria;   // Temas, Otimizacao, Plugins, Capas
    std::string descricao;
};
std::vector<ItemLoja> CatalogoLoja();
bool LojaTem(const Config& cfg, const std::string& id);
void LojaInstalar(Config& cfg, const std::string& id);

// Nome bonito a partir do caminho: tira extensao, troca _ e - por espaco.
std::string NomeBonito(const std::string& caminho);

}  // namespace dash
