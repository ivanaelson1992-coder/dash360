// Testes automaticos do nucleo da SuperDash 360.
// Rodam sozinhos e dizem PASSOU/FALHOU em cada parte.
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "dash.h"

namespace fs = std::filesystem;
static int g_falhas = 0;

void Conferir(bool ok, const char* nome) {
    std::printf("%s - %s\n", ok ? "PASSOU" : "FALHOU", nome);
    if (!ok) ++g_falhas;
}

int main() {
    const fs::path base = fs::temp_directory_path() / "superdash360-testes";
    std::error_code ec;
    fs::remove_all(base, ec);
    fs::create_directories(base / "Jogos" / "Red Dead Redemption");
    fs::create_directories(base / "Jogos" / "Content" / "4D5307E6" / "00007000");
    std::ofstream(base / "Jogos" / "Red Dead Redemption" / "default.xex") << "x";
    std::ofstream(base / "Jogos" / "Red Dead Redemption" / "outro.xex") << "x";
    std::ofstream(base / "Jogos" / "Forza_Horizon.iso") << "x";
    std::ofstream(base / "Jogos" / "Content" / "4D5307E6" / "00007000" /
                  "A1B2C3D4") << "x";
    std::ofstream(base / "Jogos" / "leiame.txt") << "x";

    auto jogos = dash::ProcurarJogos((base / "Jogos").string());
    Conferir(jogos.size() == 3, "biblioteca acha XEX + ISO + GOD (3 jogos)");
    bool temRdr = false, temForza = false, temGod = false;
    for (const auto& j : jogos) {
        if (j.nome == "Red Dead Redemption" && j.tipo == "XEX") temRdr = true;
        if (j.nome == "Forza Horizon" && j.tipo == "ISO") temForza = true;
        if (j.tipo == "GOD") temGod = true;
    }
    Conferir(temRdr, "default.xex vira jogo com nome da pasta");
    Conferir(temForza, "ISO entra com nome bonito");
    Conferir(temGod, "pasta GOD/Content entra na biblioteca");
    Conferir(dash::ProcurarJogos((base / "nao-existe").string()).empty(),
             "pasta que nao existe devolve lista vazia, sem travar");

    // Favoritos: marca, salva, le de volta.
    if (!jogos.empty()) jogos[0].favorito = true;
    const std::string arqFav = (base / "favoritos.txt").string();
    Conferir(dash::SalvarFavoritos(arqFav, jogos), "salva favoritos");
    auto lidos = dash::LerFavoritos(arqFav);
    Conferir(lidos.size() == 1 && lidos[0] == jogos[0].caminho,
             "le favoritos de volta");
    auto jogos2 = dash::ProcurarJogos((base / "Jogos").string());
    dash::MarcarFavoritos(jogos2, lidos);
    int favs = 0;
    for (const auto& j : jogos2) if (j.favorito) ++favs;
    Conferir(favs == 1, "favorito volta marcado ao reabrir");

    // Configuracao: muda, salva, le de volta.
    dash::Config cfg;
    cfg.tema = "Verde Xbox";
    cfg.tela = "4:3";
    cfg.portaFtp = 2121;
    const std::string arqCfg = (base / "config.txt").string();
    Conferir(dash::SalvarConfig(arqCfg, cfg), "salva configuracao");
    dash::Config volta = dash::LerConfig(arqCfg);
    Conferir(volta.tema == "Verde Xbox" && volta.tela == "4:3" &&
                 volta.portaFtp == 2121 && volta.perfil == "Ivanaelson",
             "configuracao volta igual (tema, tela, porta FTP, perfil)");
    Conferir(dash::LerConfig((base / "sem-config.txt").string()).portaFtp == 21,
             "sem arquivo de config usa padrao (FTP 21)");

    // Navegacao do menu com volta nas pontas.
    Conferir(dash::MoverSelecao(0, -1, 6) == 5, "menu: subir do primeiro vai ao ultimo");
    Conferir(dash::MoverSelecao(5, 1, 6) == 0, "menu: descer do ultimo volta ao primeiro");
    Conferir(dash::MoverSelecao(2, 1, 6) == 3, "menu: descer normal");

    // Capa: mesma cor sempre para o mesmo jogo.
    Conferir(dash::CorDaCapa("Forza Horizon") == dash::CorDaCapa("Forza Horizon"),
             "capa do jogo mantem a mesma cor");

    // Emuladores: 5 sistemas, ROMs por extensao, acha o .exe.
    auto sistemas = dash::SistemasEmuladores();
    Conferir(sistemas.size() == 5, "emuladores: PS2, PS1, SNES, Wii e N64");
    fs::create_directories(base / "ROMs" / "PS2");
    fs::create_directories(base / "ROMs" / "SNES");
    fs::create_directories(base / "Emuladores" / "PS2");
    std::ofstream(base / "ROMs" / "PS2" / "God_of_War.iso") << "x";
    std::ofstream(base / "ROMs" / "PS2" / "leiame.txt") << "x";
    std::ofstream(base / "ROMs" / "SNES" / "Super_Mario_World.sfc") << "x";
    std::ofstream(base / "Emuladores" / "PS2" / "pcsx2-qt.exe") << "x";
    std::ofstream(base / "Emuladores" / "PS2" / "unins000.exe") << "x";
    auto romsPs2 = dash::ProcurarRoms((base / "ROMs" / "PS2").string(), sistemas[0]);
    Conferir(romsPs2.size() == 1 && romsPs2[0].nome == "God of War",
             "ROMs de PS2 achadas pela extensao, txt ignorado");
    auto romsSnes = dash::ProcurarRoms((base / "ROMs" / "SNES").string(), sistemas[2]);
    Conferir(romsSnes.size() == 1, "ROM de Super Nintendo achada (.sfc)");
    std::string exe = dash::AcharEmulador((base / "Emuladores").string(), sistemas[0]);
    Conferir(exe.find("pcsx2") != std::string::npos,
             "acha o emulador PCSX2 e ignora desinstalador");
    Conferir(dash::AcharEmulador((base / "Emuladores").string(), sistemas[3]).empty(),
             "sistema sem emulador devolve vazio, sem travar");

    // Loja Aurora + otimizacao 60 FPS na configuracao.
    auto loja = dash::CatalogoLoja();
    Conferir(loja.size() == 9, "loja Aurora tem catalogo com 9 itens em portugues");
    dash::Config cfg2;
    Conferir(cfg2.metaFps == 60, "padrao ja vem com meta de 60 FPS");
    Conferir(cfg2.dlss5Nativo, "padrao ja vem com DLSS 5 nativo ligado");
    Conferir(cfg2.tema == "PS5" && cfg2.idioma == "Português (Brasil)",
             "padrao: tema PS5 e idioma portugues do Brasil");
    dash::LojaInstalar(cfg2, "preset-ultra60");
    dash::LojaInstalar(cfg2, "preset-ultra60");
    Conferir(dash::LojaTem(cfg2, "preset-ultra60") &&
                 cfg2.lojaInstalados == "preset-ultra60",
             "instalar da loja marca uma vez so");
    cfg2.metaFps = 120;
    cfg2.modoDesempenho = "Máximo 120";
    const std::string arqCfg2 = (base / "config2.txt").string();
    dash::SalvarConfig(arqCfg2, cfg2);
    dash::Config volta2 = dash::LerConfig(arqCfg2);
    Conferir(volta2.metaFps == 120 && volta2.modoDesempenho == "Máximo 120" &&
                 dash::LojaTem(volta2, "preset-ultra60"),
             "otimizacao e itens da loja voltam salvos");

    fs::remove_all(base, ec);
    std::printf(g_falhas == 0 ? "\nTODOS OS TESTES PASSARAM\n"
                              : "\n%d TESTE(S) FALHARAM\n", g_falhas);
    return g_falhas == 0 ? 0 : 1;
}
