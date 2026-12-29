// SuperDash 360 - janela nativa do Windows (Win32 + GDI), leve.
// Visual igual ao menu do PS2: fundo azul escuro, cubos e torres,
// "Browser" e "Configuracao do Sistema" - com as funcoes de uma
// dashboard completa de Xbox 360 desbloqueado (biblioteca XEX/ISO/GOD,
// favoritos, arquivos, rede e portas, perfil e configuracao salva).
//
// Esta e a versao de PC (previa que roda e navega de verdade, com
// teclado, mouse e controle). Rodar dentro do Xbox 360 exige o kit de
// desenvolvimento do console e a placa ligando com XeLL/RGH - o nucleo
// (biblioteca, favoritos, config) ja esta pronto e testado em dash.cpp.

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <xinput.h>
#include <shellapi.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "dash.h"

namespace fs = std::filesystem;

namespace {

enum class Tela { Inicio, Browser, Biblioteca, Favoritos, Arquivos, Config, Rede, Perfil,
                  Loja, Emuladores, Roms, Otimizacao };

HWND g_janela = nullptr;
HDC g_dc = nullptr;
HDC g_memDC = nullptr;
HBITMAP g_memBmp = nullptr;
int g_memLargura = 0, g_memAltura = 0;
double g_escala = 1.0;
int g_deslocX = 0, g_deslocY = 0;
long long g_quadro = 0;

Tela g_tela = Tela::Inicio;
int g_selecao = 0;
std::string g_base;                 // pasta do projeto (tem Jogos/)
std::vector<dash::Jogo> g_jogos;
dash::Config g_cfg;
std::string g_busca;                // filtro digitado na biblioteca
bool g_buscando = false;            // digitando a busca (tecla /)
int g_ordenacao = 0;                // 0 nome, 1 favoritos, 2 tipo
std::wstring g_aviso;               // caixa de aviso no centro (vazia = sem)
std::string g_pastaAtual;           // gerenciador de arquivos
std::vector<std::string> g_arquivos;
std::vector<bool> g_arquivoEhPasta;
WORD g_botoesAntes = 0;
int g_sistemaAtual = 0;
std::vector<dash::Jogo> g_roms;
int g_romContagem[5] = {0, 0, 0, 0, 0};
bool g_emuPronto[5] = {false, false, false, false, false};
int g_fpsAtual = 0;
Gdiplus::Image* g_fundos[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
int g_framesContados = 0;
DWORD g_ultimoSegundo = 0;

struct Clicavel { int x, y, w, h, indice; };
std::vector<Clicavel> g_clicaveis;

int X(int v) { return g_deslocX + static_cast<int>(v * g_escala); }
int Y(int v) { return g_deslocY + static_cast<int>(v * g_escala); }
int S(int v) { return std::max(1, static_cast<int>(v * g_escala)); }

std::wstring Largo(const std::string& s) {
    std::wstring w;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) { w += static_cast<wchar_t>(c); ++i; }
        else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
            w += static_cast<wchar_t>(((c & 0x1F) << 6) |
                 (static_cast<unsigned char>(s[i + 1]) & 0x3F));
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
            w += static_cast<wchar_t>(((c & 0x0F) << 12) |
                 ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6) |
                 (static_cast<unsigned char>(s[i + 2]) & 0x3F));
            i += 3;
        } else { w += L'?'; ++i; }
    }
    return w;
}

COLORREF Mistura(COLORREF a, COLORREF b, double t) {
    int r = static_cast<int>(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t);
    int g = static_cast<int>(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t);
    int bl = static_cast<int>(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t);
    return RGB(r, g, bl);
}

struct Tema { COLORREF fundo1, fundo2, cubo, cuboClaro, destaque; };
Tema TemaAtual() {
    if (g_cfg.tema == "PS5")
        return {RGB(30, 36, 50), RGB(52, 60, 78), RGB(58, 66, 84), RGB(150, 165, 190), RGB(255, 255, 255)};
    if (g_cfg.tema == "Verde Xbox")
        return {RGB(4, 18, 8), RGB(10, 60, 28), RGB(16, 80, 40), RGB(70, 200, 110), RGB(140, 255, 170)};
    if (g_cfg.tema == "Preto")
        return {RGB(5, 5, 8), RGB(35, 35, 45), RGB(45, 45, 60), RGB(120, 120, 150), RGB(220, 220, 235)};
    return {RGB(2, 6, 24), RGB(10, 30, 90), RGB(18, 45, 120), RGB(80, 140, 255), RGB(150, 200, 255)};
}

HBRUSH Pincel(COLORREF cor) {
    static std::map<COLORREF, HBRUSH> cache;
    auto it = cache.find(cor);
    if (it != cache.end()) return it->second;
    HBRUSH b = CreateSolidBrush(cor);
    cache[cor] = b;
    return b;
}
HPEN Caneta(COLORREF cor, int largura) {
    static std::map<long long, HPEN> cache;
    long long chave = (static_cast<long long>(cor) << 8) | largura;
    auto it = cache.find(chave);
    if (it != cache.end()) return it->second;
    HPEN p = CreatePen(PS_SOLID, largura, cor);
    cache[chave] = p;
    return p;
}
HFONT Fonte(int tamanho, bool negrito) {
    static std::map<int, HFONT> cache;
    int chave = tamanho * 2 + (negrito ? 1 : 0);
    auto it = cache.find(chave);
    if (it != cache.end()) return it->second;
    HFONT f = CreateFontW(-tamanho, 0, 0, 0, negrito ? FW_BOLD : FW_NORMAL,
                          FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                          DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    cache[chave] = f;
    return f;
}

void Retangulo(int x, int y, int w, int h, COLORREF cor) {
    RECT r{X(x), Y(y), X(x + w), Y(y + h)};
    FillRect(g_dc, &r, Pincel(cor));
}
void RetanguloRedondo(int x, int y, int w, int h, int raio, COLORREF cor) {
    HGDIOBJ pb = SelectObject(g_dc, Pincel(cor));
    HGDIOBJ pp = SelectObject(g_dc, GetStockObject(NULL_PEN));
    RoundRect(g_dc, X(x), Y(y), X(x + w), Y(y + h), S(raio), S(raio));
    SelectObject(g_dc, pb);
    SelectObject(g_dc, pp);
}
void Contorno(int x, int y, int w, int h, COLORREF cor, int largura) {
    HGDIOBJ pb = SelectObject(g_dc, GetStockObject(NULL_BRUSH));
    HGDIOBJ pp = SelectObject(g_dc, Caneta(cor, S(largura)));
    Rectangle(g_dc, X(x), Y(y), X(x + w), Y(y + h));
    SelectObject(g_dc, pb);
    SelectObject(g_dc, pp);
}
void Linha(int x1, int y1, int x2, int y2, COLORREF cor, int largura) {
    HGDIOBJ pp = SelectObject(g_dc, Caneta(cor, S(largura)));
    MoveToEx(g_dc, X(x1), Y(y1), nullptr);
    LineTo(g_dc, X(x2), Y(y2));
    SelectObject(g_dc, pp);
}
void Texto(int x, int y, const std::wstring& texto, int tamanho, COLORREF cor,
           bool negrito = false, UINT alinhamento = TA_LEFT) {
    HGDIOBJ pf = SelectObject(g_dc, Fonte(S(tamanho), negrito));
    SetBkMode(g_dc, TRANSPARENT);
    SetTextColor(g_dc, cor);
    SetTextAlign(g_dc, alinhamento);
    TextOutW(g_dc, X(x), Y(y), texto.c_str(), static_cast<int>(texto.size()));
    SetTextAlign(g_dc, TA_LEFT);
    SelectObject(g_dc, pf);
}
// Texto que quebra em linhas dentro de uma largura (para nomes de jogo).
void TextoQuebrado(int x, int y, int w, int h, const std::wstring& texto,
                   int tamanho, COLORREF cor, bool negrito) {
    HGDIOBJ pf = SelectObject(g_dc, Fonte(S(tamanho), negrito));
    SetBkMode(g_dc, TRANSPARENT);
    SetTextColor(g_dc, cor);
    RECT r{X(x), Y(y), X(x + w), Y(y + h)};
    DrawTextW(g_dc, texto.c_str(), -1, &r,
              DT_WORDBREAK | DT_CENTER | DT_NOPREFIX);
    SelectObject(g_dc, pf);
}

// Cubo isométrico igual aos do menu do PS2 (3 faces, aresta clara).
void Cubo(int cx, int cy, int tam, COLORREF base, COLORREF clara) {
    int dx = tam / 2, dy = tam / 4;
    POINT topo[] = {{X(cx), Y(cy - tam)}, {X(cx + dx), Y(cy - tam + dy)},
                    {X(cx), Y(cy - tam + 2 * dy)}, {X(cx - dx), Y(cy - tam + dy)}};
    POINT esquerda[] = {{X(cx - dx), Y(cy - tam + dy)}, {X(cx), Y(cy - tam + 2 * dy)},
                        {X(cx), Y(cy)}, {X(cx - dx), Y(cy - dy)}};
    POINT direita[] = {{X(cx), Y(cy - tam + 2 * dy)}, {X(cx + dx), Y(cy - tam + dy)},
                       {X(cx + dx), Y(cy - dy)}, {X(cx), Y(cy)}};
    auto face = [&](POINT* pts, COLORREF cor) {
        HGDIOBJ pb = SelectObject(g_dc, Pincel(cor));
        HGDIOBJ pp = SelectObject(g_dc, Caneta(clara, S(1)));
        Polygon(g_dc, pts, 4);
        SelectObject(g_dc, pb);
        SelectObject(g_dc, pp);
    };
    face(esquerda, Mistura(base, RGB(0, 0, 0), 0.35));
    face(direita, base);
    face(topo, Mistura(base, clara, 0.45));
}

void Estrela(int cx, int cy, int raio, COLORREF cor) {
    POINT pts[10];
    for (int i = 0; i < 10; ++i) {
        double ang = -1.5708 + i * 0.6283;
        int r = (i % 2 == 0) ? raio : raio * 45 / 100;
        pts[i] = {X(cx + static_cast<int>(std::cos(ang) * r)),
                  Y(cy + static_cast<int>(std::sin(ang) * r))};
    }
    HGDIOBJ pb = SelectObject(g_dc, Pincel(cor));
    HGDIOBJ pp = SelectObject(g_dc, GetStockObject(NULL_PEN));
    Polygon(g_dc, pts, 10);
    SelectObject(g_dc, pb);
    SelectObject(g_dc, pp);
}

void FundoArtePS5(int indice) {
    // Paleta de cada item: a arte de fundo troca ao navegar, como no PS5.
    static const COLORREF paletas[][3] = {
        {RGB(16, 42, 110), RGB(40, 110, 200), RGB(120, 200, 255)},
        {RGB(38, 42, 56), RGB(80, 88, 110), RGB(190, 200, 220)},
        {RGB(10, 60, 44), RGB(20, 130, 84), RGB(140, 240, 190)},
        {RGB(52, 18, 92), RGB(128, 44, 170), RGB(255, 160, 240)},
        {RGB(92, 34, 10), RGB(190, 84, 24), RGB(255, 190, 110)},
        {RGB(8, 62, 84), RGB(14, 140, 170), RGB(130, 240, 255)},
        {RGB(92, 66, 8), RGB(190, 140, 20), RGB(255, 230, 140)},
        {RGB(70, 44, 16), RGB(150, 102, 40), RGB(255, 214, 150)},
        {RGB(12, 52, 92), RGB(24, 110, 170), RGB(140, 220, 255)},
        {RGB(34, 34, 104), RGB(80, 80, 200), RGB(180, 190, 255)},
        {RGB(64, 18, 22), RGB(150, 40, 48), RGB(255, 170, 170)},
    };
    const COLORREF* pal = paletas[indice % 11];
    for (int i = 0; i < 36; ++i)
        Retangulo(0, i * 20, 1280, 21, Mistura(pal[0], pal[1], i / 35.0));
    // Formas grandes e suaves da arte (círculos, estrelas, faixas).
    for (int i = 0; i < 6; ++i) {
        int cx = 240 + (i * 211 + indice * 67) % 1000;
        int cy = 180 + (i * 149 + indice * 41) % 460;
        int r = 90 + (i * 53) % 150;
        HGDIOBJ pb = SelectObject(g_dc, Pincel(Mistura(pal[1], pal[2], 0.10 + i * 0.04)));
        HGDIOBJ pp = SelectObject(g_dc, GetStockObject(NULL_PEN));
        Ellipse(g_dc, X(cx - r), Y(cy - r), X(cx + r), Y(cy + r));
        SelectObject(g_dc, pb);
        SelectObject(g_dc, pp);
    }
    for (int i = 0; i < 7; ++i) {
        int cx = 120 + (i * 187 + indice * 83) % 1120;
        int cy = 140 + (i * 173 + indice * 59) % 500;
        Estrela(cx, cy, 34 + (i * 29) % 64, Mistura(pal[1], pal[2], 0.25));
    }
    for (int i = 0; i < 4; ++i) {
        int x = -200 + i * 420 + indice * 23;
        Linha(x, 720, x + 520, 60, Mistura(pal[1], pal[2], 0.16), 34);
    }
}

int ArteDoJogo(const std::string& nome) {
    std::string n = nome;
    for (char& ch : n) ch = static_cast<char>(std::tolower((unsigned char)ch));
    auto tem = [&](const char* palavra) { return n.find(palavra) != std::string::npos; };
    if (tem("forza") || tem("need") || tem("corrida") || tem("racing") || tem("gran"))
        return 1;
    if (tem("red dead") || tem("oeste") || tem("western")) return 2;
    if (tem("fifa") || tem("futebol") || tem("soccer") || tem("pes")) return 3;
    if (tem("halo") || tem("espacial") || tem("space") || tem("star")) return 4;
    return 1 + static_cast<int>(dash::CorDaCapa(nome) % 4);
}

void DesenharArteAnimada(int indice) {
    Gdiplus::Image* img = g_fundos[indice];
    if (!img) { FundoArtePS5(indice); return; }
    double t = g_quadro / 60.0;
    double zoom = 1.10 + 0.05 * std::sin(t * 0.25);
    int w = static_cast<int>(1280 * zoom), h = static_cast<int>(720 * zoom);
    int x = (1280 - w) / 2 + static_cast<int>(24 * std::sin(t * 0.18));
    int y = (720 - h) / 2 + static_cast<int>(14 * std::cos(t * 0.15));
    Gdiplus::Graphics graf(g_dc);
    graf.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    graf.DrawImage(img, X(x), Y(y), S(w), S(h));
    // Particulas de luz subindo, como o fundo animado do PS5.
    for (int i = 0; i < 40; ++i) {
        int px = (i * 173 + static_cast<int>(t * (8 + i % 5))) % 1280;
        int py = 720 - ((i * 269 + static_cast<int>(t * (14 + i % 7))) % 720);
        int brilho = 170 + (i * 37) % 80;
        Retangulo(px, py, 3, 3, RGB(brilho, brilho, 255));
    }
}

std::vector<int> JogosVisiveis(bool soFavoritos);

void Fundo() {
    Tema t = TemaAtual();
    if (g_cfg.tema == "PS5" &&
        (g_tela == Tela::Inicio || g_tela == Tela::Biblioteca ||
         g_tela == Tela::Favoritos)) {
        // Igual ao PS5: ao passar por cima do jogo, a arte dele aparece
        // animada atras (zoom e deslize lentos com particulas).
        int arte = 0;
        if (g_tela != Tela::Inicio) {
            auto idx = JogosVisiveis(g_tela == Tela::Favoritos);
            if (!idx.empty() && g_selecao < static_cast<int>(idx.size()))
                arte = ArteDoJogo(g_jogos[idx[g_selecao]].nome);
        }
        DesenharArteAnimada(arte);
        return;
    }
    if (g_cfg.tema == "PS5") {
        // Fundo original do PS5: cinza-azulado suave, brilho no centro,
        // ondas discretas e partículas pequenas. Sem feixes nem contraste.
        for (int i = 0; i < 36; ++i) {
            COLORREF cor = Mistura(t.fundo2, t.fundo1, i / 35.0);
            Retangulo(0, i * 20, 1280, 21, cor);
        }
        for (int onda = 0; onda < 4; ++onda) {
            COLORREF cor = Mistura(t.fundo1, RGB(170, 185, 215), 0.16 + onda * 0.05);
            int anteriorX = 0, anteriorY = 0;
            for (int x = 0; x <= 1280; x += 32) {
                int y = 470 + onda * 52 +
                        static_cast<int>(std::sin(x / 210.0 + onda * 1.3 +
                                                  g_quadro / 240.0) * 26);
                if (x > 0) Linha(anteriorX, anteriorY, x, y, cor, 2);
                anteriorX = x;
                anteriorY = y;
            }
        }
        for (int i = 0; i < 90; ++i) {
            int x = (i * 173) % 1280;
            int y = (i * 269 + static_cast<int>(g_quadro / 10) * (1 + i % 3)) % 720;
            int brilho = 120 + (i * 37) % 90;
            Retangulo(x, y, 2, 2, RGB(brilho, brilho + 8, brilho + 26));
        }
        return;
    }
    for (int i = 0; i < 36; ++i) {
        COLORREF cor = Mistura(t.fundo1, t.fundo2, i / 35.0);
        Retangulo(0, i * 20, 1280, 21, cor);
    }
    // Torres de cubos do lado direito, alturas diferentes (PS2).
    const int torres[][2] = {{880, 3}, {960, 5}, {1040, 4}, {1120, 7}, {1200, 5}};
    for (auto& torre : torres) {
        for (int i = 0; i < torre[1]; ++i) {
            int flutua = static_cast<int>(std::sin((g_quadro + i * 27) / 84.0) * 3);
            Cubo(torre[0], 700 - i * 62 + flutua, 62, t.cubo, t.cuboClaro);
        }
    }
    // Cubos soltos flutuando.
    const int soltos[][3] = {{180, 150, 34}, {320, 90, 22}, {700, 120, 28},
                             {90, 420, 26}, {620, 620, 20}, {430, 640, 30}};
    int k = 0;
    for (auto& c : soltos) {
        int flutua = static_cast<int>(std::sin((g_quadro + k * 51) / 72.0) * 6);
        Cubo(c[0], c[1] + flutua, c[2], t.cubo, t.cuboClaro);
        ++k;
    }
    // Linha de luz no chao.
    Linha(0, 700, 1280, 700, t.cuboClaro, 2);
}

void Cabecalho(const std::wstring& titulo) {
    Tema t = TemaAtual();
    // Barra de cima igual à do PS5: abas à esquerda, perfil à direita.
    Texto(64, 34, L"Jogos", 27, RGB(255, 255, 255), true);
    Texto(168, 38, L"Mídia", 24, RGB(160, 170, 190));
    // Ícones de busca e configurações, sem texto, como no PS5.
    HGDIOBJ pbBusca = SelectObject(g_dc, GetStockObject(NULL_BRUSH));
    HGDIOBJ ppBusca = SelectObject(g_dc, Caneta(RGB(255, 255, 255), S(3)));
    Ellipse(g_dc, X(972), Y(38), X(996), Y(62));
    SelectObject(g_dc, pbBusca);
    SelectObject(g_dc, ppBusca);
    Linha(992, 58, 1006, 72, RGB(255, 255, 255), 3);
    Texto(1024, 34, L"⚙", 30, RGB(255, 255, 255), false, TA_CENTER);
    HGDIOBJ pb = SelectObject(g_dc, Pincel(t.cubo));
    HGDIOBJ pp = SelectObject(g_dc, Caneta(RGB(255, 255, 255), S(2)));
    Ellipse(g_dc, X(1086), Y(28), X(1130), Y(72));
    SelectObject(g_dc, pb);
    SelectObject(g_dc, pp);
    std::wstring inicial(1, g_cfg.perfil.empty() ? L'I' : Largo(g_cfg.perfil)[0]);
    Texto(1108, 36, inicial, 24, RGB(255, 255, 255), true, TA_CENTER);
    SYSTEMTIME agora;
    GetLocalTime(&agora);
    wchar_t relogio[64];
    swprintf(relogio, 64, L"%02d:%02d", agora.wHour, agora.wMinute);
    Texto(1216, 38, relogio, 22, RGB(255, 255, 255), false, TA_RIGHT);
    if (!titulo.empty())
        Texto(64, 92, titulo, 34, RGB(255, 255, 255), true);
    if (g_cfg.mostrarFps) {
        wchar_t fps[64];
        swprintf(fps, 64, L"%d FPS  (meta %d)", g_fpsAtual, g_cfg.metaFps);
        Texto(1216, 682, fps, 16, RGB(225, 232, 245), false, TA_RIGHT);
    }
}

void Rodape(const std::wstring& ajuda) {
    Texto(64, 682, ajuda, 17, RGB(190, 200, 220));
}

void ItemMenu(int indice, int x, int y, const std::wstring& texto,
              const std::wstring& valor = L"") {
    Tema t = TemaAtual();
    bool sel = (indice == g_selecao);
    if (sel) {
        RetanguloRedondo(x - 20, y - 7, 660, 50, 14,
                         Mistura(t.cubo, RGB(255, 255, 255), 0.10));
        HGDIOBJ pb = SelectObject(g_dc, GetStockObject(NULL_BRUSH));
        HGDIOBJ pp = SelectObject(g_dc, Caneta(RGB(210, 218, 232), S(1)));
        RoundRect(g_dc, X(x - 20), Y(y - 7), X(x + 640), Y(y + 43), S(14), S(14));
        SelectObject(g_dc, pb);
        SelectObject(g_dc, pp);
    }
    Texto(x, y, texto, 26, sel ? RGB(255, 255, 255) : RGB(198, 206, 220), sel);
    if (!valor.empty())
        Texto(x + 620, y + 3, valor, 21,
              sel ? RGB(255, 255, 255) : RGB(140, 155, 180), sel, TA_RIGHT);
    g_clicaveis.push_back({x - 24, y - 8, 672, 52, indice});
}

void Aviso(const std::wstring& texto) { g_aviso = texto; }
void Som(int freq) { if (g_cfg.somMenu) Beep(freq, 28); }

std::string AcharBase() {
    std::error_code ec;
    fs::path atual = fs::current_path(ec);
    if (fs::is_directory(atual / "Jogos", ec)) return atual.string();
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    fs::path pastaExe = fs::path(exe).parent_path();
    if (fs::is_directory(pastaExe / "Jogos", ec)) return pastaExe.string();
    if (fs::is_directory(pastaExe.parent_path() / "Jogos", ec))
        return pastaExe.parent_path().string();
    if (fs::is_directory(pastaExe.parent_path().parent_path() / "Jogos", ec))
        return pastaExe.parent_path().parent_path().string();
    return atual.string();
}

void AtualizarEmuladores() {
    auto sistemas = dash::SistemasEmuladores();
    for (int i = 0; i < 5; ++i) {
        std::error_code ec;
        fs::create_directories(fs::path(g_base) / "ROMs" / sistemas[i].id, ec);
        fs::create_directories(fs::path(g_base) / "Emuladores" / sistemas[i].id, ec);
        g_romContagem[i] = static_cast<int>(dash::ProcurarRoms(
            (fs::path(g_base) / "ROMs" / sistemas[i].id).string(), sistemas[i]).size());
        g_emuPronto[i] = !dash::AcharEmulador(
            (fs::path(g_base) / "Emuladores").string(), sistemas[i]).empty();
    }
}

void CarregarTudo() {
    g_base = AcharBase();
    g_cfg = dash::LerConfig((fs::path(g_base) / "config.txt").string());
    g_jogos = dash::ProcurarJogos((fs::path(g_base) / "Jogos").string());
    dash::MarcarFavoritos(
        g_jogos, dash::LerFavoritos((fs::path(g_base) / "favoritos.txt").string()));
    g_pastaAtual = g_base;
    AtualizarEmuladores();
}

void SalvarTudo() {
    dash::SalvarConfig((fs::path(g_base) / "config.txt").string(), g_cfg);
    dash::SalvarFavoritos((fs::path(g_base) / "favoritos.txt").string(), g_jogos);
}

// Indices dos jogos que aparecem na tela atual (busca + ordenacao).
std::vector<int> JogosVisiveis(bool soFavoritos) {
    std::vector<int> idx;
    std::string busca = g_busca;
    std::transform(busca.begin(), busca.end(), busca.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    for (int i = 0; i < static_cast<int>(g_jogos.size()); ++i) {
        if (soFavoritos && !g_jogos[i].favorito) continue;
        std::string nome = g_jogos[i].nome;
        std::transform(nome.begin(), nome.end(), nome.begin(),
                       [](unsigned char c) { return std::tolower(c); });
        if (!busca.empty() && nome.find(busca) == std::string::npos) continue;
        idx.push_back(i);
    }
    if (g_ordenacao == 1) {
        std::stable_sort(idx.begin(), idx.end(), [](int a, int b) {
            return g_jogos[a].favorito > g_jogos[b].favorito;
        });
    } else if (g_ordenacao == 2) {
        std::stable_sort(idx.begin(), idx.end(), [](int a, int b) {
            return g_jogos[a].tipo < g_jogos[b].tipo;
        });
    }
    return idx;
}

void ListarArquivos() {
    g_arquivos.clear();
    g_arquivoEhPasta.clear();
    std::error_code ec;
    std::vector<std::pair<std::string, bool>> itens;
    for (auto& e : fs::directory_iterator(g_pastaAtual, ec)) {
        itens.push_back({e.path().filename().string(), e.is_directory(ec)});
    }
    std::sort(itens.begin(), itens.end(),
              [](const auto& a, const auto& b) {
                  if (a.second != b.second) return a.second > b.second;
                  return a.first < b.first;
              });
    for (auto& i : itens) {
        g_arquivos.push_back(i.first);
        g_arquivoEhPasta.push_back(i.second);
    }
}

int TotalItens() {
    switch (g_tela) {
        case Tela::Inicio: return 11;
        case Tela::Loja: return static_cast<int>(dash::CatalogoLoja().size());
        case Tela::Emuladores: return 5;
        case Tela::Roms: return static_cast<int>(g_roms.size());
        case Tela::Otimizacao: return 9;
        case Tela::Browser: return 4;
        case Tela::Biblioteca: return static_cast<int>(JogosVisiveis(false).size());
        case Tela::Favoritos: return static_cast<int>(JogosVisiveis(true).size());
        case Tela::Arquivos: return static_cast<int>(g_arquivos.size());
        case Tela::Config: return 8;
        default: return 0;
    }
}

void IrPara(Tela tela) {
    g_tela = tela;
    g_selecao = 0;
    if (tela == Tela::Arquivos) ListarArquivos();
    InvalidateRect(g_janela, nullptr, FALSE);
}

void DesenharInicio() {
    Cabecalho(L"");
    struct Bloco { const wchar_t* nome; const wchar_t* sigla; COLORREF cor; };
    const Bloco blocos[] = {
        {L"Navegador", L"N", RGB(20, 80, 190)},
        {L"Configurações do Sistema", L"⚙", RGB(90, 98, 116)},
        {L"Biblioteca de Jogos", L"B", RGB(18, 140, 90)},
        {L"Loja Aurora", L"L", RGB(0, 112, 209)},
        {L"Emuladores", L"E", RGB(210, 96, 28)},
        {L"Otimização 60 FPS", L"60", RGB(16, 160, 190)},
        {L"Favoritos", L"★", RGB(210, 160, 24)},
        {L"Gerenciador de Arquivos", L"A", RGB(170, 116, 44)},
        {L"Rede e Portas", L"R", RGB(28, 130, 200)},
        {L"Perfil", L"I", RGB(96, 96, 220)},
        {L"Sair", L"⏻", RGB(180, 52, 60)},
    };
    const int total = 11, visiveis = 10;
    int primeiro = std::max(0, std::min(g_selecao - 2, total - visiveis));
    int x = 64;
    for (int v = 0; v < visiveis; ++v) {
        int i = primeiro + v;
        bool sel = (i == g_selecao);
        int tam = sel ? 132 : 86;
        int y = 104;
        RetanguloRedondo(x, y, tam, tam, 14, blocos[i].cor);
        RetanguloRedondo(x, y, tam, tam / 3, 14,
                         Mistura(blocos[i].cor, RGB(255, 255, 255), 0.18));
        Texto(x + tam / 2, y + tam / 2 - (sel ? 30 : 22), blocos[i].sigla,
              sel ? 54 : 38, RGB(255, 255, 255), true, TA_CENTER);
        if (sel) {
            HGDIOBJ pb = SelectObject(g_dc, GetStockObject(NULL_BRUSH));
            HGDIOBJ pp = SelectObject(g_dc, Caneta(RGB(255, 255, 255), S(3)));
            RoundRect(g_dc, X(x - 3), Y(y - 3), X(x + tam + 3), Y(y + tam + 3),
                      S(16), S(16));
            SelectObject(g_dc, pb);
            SelectObject(g_dc, pp);
            Texto(x + tam + 18, y + tam - 34, blocos[i].nome, 21,
                  RGB(255, 255, 255));
        }
        g_clicaveis.push_back({x, y, tam, tam, i});
        x += tam + 14 + (sel ? 150 : 0);
    }
    Texto(66, 454, blocos[g_selecao].nome, 46, RGB(0, 0, 0), true);
    Texto(64, 452, blocos[g_selecao].nome, 46, RGB(255, 255, 255), true);
    Texto(64, 516, L"SuperDash 360  •  Português (Brasil)", 20,
          RGB(225, 232, 245));
    Rodape(L"←→ Mover      [X] Selecionar      F11 Tela cheia");
}

void DesenharBrowser() {
    Cabecalho(L"Navegador");
    wchar_t hdd[80];
    swprintf(hdd, 80, L"%d jogo(s) na biblioteca",
             static_cast<int>(g_jogos.size()));
    ItemMenu(0, 150, 170, L"Disco rígido", hdd);
    ItemMenu(1, 150, 240, L"Cartão de memória", Largo(g_cfg.perfil));
    ItemMenu(2, 150, 310, L"USB / pasta de jogos", L"arquivos");
    ItemMenu(3, 150, 380, L"Disco (DVD)", L"sem disco");
    Rodape(L"↑↓ Mover      [X] Abrir      [O] Voltar");
}

void DesenharGrade(bool soFavoritos) {
    std::vector<int> idx = JogosVisiveis(soFavoritos);
    std::wstring titulo = soFavoritos ? L"Favoritos" : L"Biblioteca de Jogos";
    if (!g_busca.empty()) titulo += L"   busca: " + Largo(g_busca);
    Cabecalho(titulo);
    if (idx.empty()) {
        Texto(640, 320,
              soFavoritos ? L"Nenhum favorito ainda. Na biblioteca, aperte F no jogo."
                          : L"Nenhum jogo achado. Coloque os jogos na pasta Jogos",
              24, RGB(255, 255, 255), true, TA_CENTER);
        Texto(640, 365, L"(pasta com default.xex, arquivo .iso ou pasta GOD/Content)",
              19, RGB(225, 232, 245), false, TA_CENTER);
        Rodape(L"[O] Voltar");
        return;
    }
    int primeiro = std::max(0, std::min(g_selecao - 2,
                                        static_cast<int>(idx.size()) - 10));
    int x = 64;
    for (int pos = primeiro; pos < static_cast<int>(idx.size()) && pos < primeiro + 10;
         ++pos) {
        const dash::Jogo& j = g_jogos[idx[pos]];
        bool sel = (pos == g_selecao);
        int tam = sel ? 132 : 86;
        int y = 150;
        unsigned int cor = dash::CorDaCapa(j.nome);
        COLORREF capa = RGB((cor >> 16) & 255, (cor >> 8) & 255, cor & 255);
        RetanguloRedondo(x, y, tam, tam, 14, capa);
        RetanguloRedondo(x, y, tam, tam / 3, 14,
                         Mistura(capa, RGB(255, 255, 255), 0.18));
        std::wstring inicial(1, j.nome.empty() ? L'?' : Largo(j.nome)[0]);
        Texto(x + tam / 2, y + tam / 2 - (sel ? 30 : 22), inicial,
              sel ? 54 : 38, RGB(255, 255, 255), true, TA_CENTER);
        if (j.favorito)
            Texto(x + tam - 8, y + 4, L"★", 20, RGB(255, 210, 60), true, TA_RIGHT);
        if (sel) {
            Contorno(x - 3, y - 3, tam + 6, tam + 6, RGB(255, 255, 255), 3);
            Texto(x + tam + 18, y + tam - 34, Largo(j.nome), 21, RGB(255, 255, 255));
        }
        g_clicaveis.push_back({x, y, tam, tam, pos});
        x += tam + 14 + (sel ? 170 : 0);
    }
    const dash::Jogo& atual = g_jogos[idx[g_selecao]];
    Texto(66, 454, Largo(atual.nome), 46, RGB(0, 0, 0), true);
    Texto(64, 452, Largo(atual.nome), 46, RGB(255, 255, 255), true);
    std::wstring linha = Largo(atual.tipo) + L"  •  Xbox 360";
    if (g_cfg.dlss5Nativo) linha += L"  •  DLSS 5 ligado ao instalar";
    Texto(64, 516, linha, 20, RGB(225, 232, 245));
    Rodape(g_buscando ? L"Buscando... digite o nome   Enter Terminar   Esc Limpar"
                      : L"←→ Passar pelos jogos   [X] Abrir   F/Y Favorito   Tab Ordenar   / Buscar   [O] Voltar");
}

void DesenharArquivos() {
    Cabecalho(L"Gerenciador de Arquivos");
    Texto(150, 118, Largo(g_pastaAtual), 17, RGB(170, 195, 235));
    int inicio = std::max(0, std::min(g_selecao - 4,
                                      static_cast<int>(g_arquivos.size()) - 9));
    for (int i = inicio; i < static_cast<int>(g_arquivos.size()) && i < inicio + 9; ++i) {
        std::wstring nome = (g_arquivoEhPasta[i] ? L"[pasta]  " : L"          ") +
                            Largo(g_arquivos[i]);
        ItemMenu(i, 150, 158 + (i - inicio) * 52, nome);
    }
    if (g_arquivos.empty())
        Texto(150, 180, L"Pasta vazia.", 24, RGB(220, 230, 255));
    Rodape(L"↑↓ Mover   [X] Entrar na pasta   Apagar: pasta de cima   [O] Voltar");
}

std::wstring ValorConfig(int i) {
    switch (i) {
        case 0: return Largo(g_cfg.idioma);
        case 1: return Largo(g_cfg.tela);
        case 2: return Largo(g_cfg.video);
        case 3: return Largo(g_cfg.tema);
        case 4: return g_cfg.somMenu ? L"Ligado" : L"Desligado";
        case 5: return std::to_wstring(g_cfg.portaFtp);
        case 6: return std::to_wstring(g_cfg.portaHttp);
        default: return L"";
    }
}

void DesenharConfig() {
    Cabecalho(L"Configuração do Sistema");
    const wchar_t* itens[] = {L"Idioma", L"Tela", L"Saída de vídeo", L"Tema",
                              L"Som do menu", L"Porta FTP", L"Porta HTTP",
                              L"Salvar e voltar"};
    for (int i = 0; i < 8; ++i)
        ItemMenu(i, 150, 150 + i * 58, itens[i], ValorConfig(i));
    Rodape(L"↑↓ Mover      ←→ Trocar valor      Enter Salvar      [O] Voltar");
}

void DesenharRede() {
    Cabecalho(L"Rede e Portas");
    wchar_t linhas[6][128];
    swprintf(linhas[0], 128, L"Porta FTP:   %d   (passar jogos pelo cabo de rede)", g_cfg.portaFtp);
    swprintf(linhas[1], 128, L"Porta HTTP:  %d   (página da dash no navegador)", g_cfg.portaHttp);
    swprintf(linhas[2], 128, L"Usuário FTP: xbox      Senha FTP: xbox");
    swprintf(linhas[3], 128, L"Perfil: %s", Largo(g_cfg.perfil).c_str());
    swprintf(linhas[4], 128, L"Jogos na biblioteca: %d", static_cast<int>(g_jogos.size()));
    swprintf(linhas[5], 128, L"No PC as portas ficam salvas; o servidor liga na versão do console.");
    for (int i = 0; i < 6; ++i)
        Texto(150, 180 + i * 58, linhas[i], 24,
              i == 5 ? RGB(170, 195, 235) : RGB(235, 242, 255));
    Rodape(L"[O] Voltar      (troque as portas em Configuração do Sistema)");
}

void DesenharPerfil() {
    Cabecalho(L"Perfil");
    Tema t = TemaAtual();
    HGDIOBJ pb = SelectObject(g_dc, Pincel(t.cubo));
    HGDIOBJ pp = SelectObject(g_dc, Caneta(t.cuboClaro, S(3)));
    Ellipse(g_dc, X(170), Y(170), X(330), Y(330));
    SelectObject(g_dc, pb);
    SelectObject(g_dc, pp);
    std::wstring inicial(1, g_cfg.perfil.empty() ? L'I' : Largo(g_cfg.perfil)[0]);
    Texto(250, 205, inicial, 84, RGB(255, 255, 255), true, TA_CENTER);
    Texto(380, 190, Largo(g_cfg.perfil), 40, RGB(255, 255, 255), true);
    int favs = 0;
    for (auto& j : g_jogos) if (j.favorito) ++favs;
    wchar_t info[128];
    swprintf(info, 128, L"%d jogo(s)  •  %d favorito(s)", static_cast<int>(g_jogos.size()), favs);
    Texto(380, 250, info, 24, t.destaque);
    Texto(380, 300, L"Cartão de memória: perfil e favoritos salvos nesta pasta.", 21,
          RGB(200, 215, 245));
    Rodape(L"[O] Voltar");
}

void DesenharLoja() {
    Cabecalho(L"Loja Aurora");
    auto itens = dash::CatalogoLoja();
    for (int i = 0; i < static_cast<int>(itens.size()); ++i) {
        bool instalado = dash::LojaTem(g_cfg, itens[i].id);
        ItemMenu(i, 150, 140 + i * 54, Largo(itens[i].nome),
                 instalado ? L"✓ instalado" : Largo(itens[i].categoria));
    }
    if (g_selecao < static_cast<int>(itens.size()))
        Texto(150, 592, Largo(itens[g_selecao].descricao), 19, RGB(190, 210, 245));
    Rodape(L"↑↓ Mover      [X] Instalar e aplicar      [O] Voltar");
}

void DesenharEmuladores() {
    Cabecalho(L"Emuladores");
    auto sistemas = dash::SistemasEmuladores();
    for (int i = 0; i < 5; ++i) {
        wchar_t valor[48];
        swprintf(valor, 48, L"%d jogo(s)", g_romContagem[i]);
        ItemMenu(i, 150, 152 + i * 72, Largo(sistemas[i].nome), valor);
        Texto(150, 152 + i * 72 + 38,
              Largo(sistemas[i].emulador) +
                  (g_emuPronto[i] ? L" pronto para jogar"
                                  : L" — colocar o programa em Emuladores/" +
                                        Largo(sistemas[i].id)),
              17, g_emuPronto[i] ? RGB(140, 255, 170) : RGB(170, 195, 235));
    }
    Texto(150, 548, L"Jogos na pasta ROMs de cada sistema  •  emulador na pasta Emuladores", 18,
          RGB(170, 195, 235));
    Rodape(L"↑↓ Mover      [X] Ver jogos      [O] Voltar");
}

void DesenharRoms() {
    auto sistemas = dash::SistemasEmuladores();
    Cabecalho(Largo(sistemas[g_sistemaAtual].nome) + L"  •  " +
              Largo(sistemas[g_sistemaAtual].emulador));
    if (g_roms.empty()) {
        Texto(150, 200, L"Nenhum jogo achado nesta pasta:", 24, RGB(235, 242, 255));
        Texto(150, 245, Largo((fs::path(g_base) / "ROMs" /
                               sistemas[g_sistemaAtual].id).string()),
              19, RGB(170, 195, 235));
        Texto(150, 300, L"Coloque seus jogos lá e aperte F5 para recarregar.", 21,
              RGB(200, 215, 245));
    }
    int inicio = std::max(0, std::min(g_selecao - 4,
                                      static_cast<int>(g_roms.size()) - 9));
    for (int i = inicio; i < static_cast<int>(g_roms.size()) && i < inicio + 9; ++i)
        ItemMenu(i, 150, 150 + (i - inicio) * 52, Largo(g_roms[i].nome),
                 Largo(g_roms[i].tipo));
    Rodape(L"↑↓ Mover      [X] Jogar      [O] Voltar aos emuladores");
}

std::wstring ValorOtimizacao(int i) {
    switch (i) {
        case 0: return std::to_wstring(g_cfg.metaFps) + L" FPS";
        case 1: return Largo(g_cfg.modoDesempenho);
        case 2: return g_cfg.vsync ? L"Ligado" : L"Desligado";
        case 3: return Largo(g_cfg.resolucaoInterna);
        case 4: return g_cfg.framePacing ? L"Ligado" : L"Desligado";
        case 5: return g_cfg.cacheShaders ? L"Ligado" : L"Desligado";
        case 6: return g_cfg.mostrarFps ? L"Ligado" : L"Desligado";
        case 7: return g_cfg.dlss5Nativo ? L"Ligado" : L"Desligado";
        default: return L"";
    }
}

void DesenharOtimizacao() {
    Cabecalho(L"Super Otimização — 60 FPS");
    const wchar_t* itens[] = {L"Meta de FPS", L"Modo de desempenho", L"Sincronização vertical",
                              L"Resolução interna", L"Ritmo de quadros estável",
                              L"Cache de efeitos gráficos", L"Mostrar FPS na tela",
                              L"DLSS 5 nativo ao instalar o jogo",
                              L"Aplicar ajuste pronto Máximo 60 FPS"};
    for (int i = 0; i < 9; ++i)
        ItemMenu(i, 150, 128 + i * 50, itens[i], ValorOtimizacao(i));
    Texto(150, 592, L"DLSS 5 liga sozinho no jogo compatível com placa RTX 50.", 18,
          RGB(170, 195, 235));
    Rodape(L"↑↓ Mover      ←→ Trocar valor      Enter Aplicar      [O] Voltar");
}

void Desenhar() {
    g_clicaveis.clear();
    Fundo();
    switch (g_tela) {
        case Tela::Inicio: DesenharInicio(); break;
        case Tela::Browser: DesenharBrowser(); break;
        case Tela::Biblioteca: DesenharGrade(false); break;
        case Tela::Favoritos: DesenharGrade(true); break;
        case Tela::Arquivos: DesenharArquivos(); break;
        case Tela::Config: DesenharConfig(); break;
        case Tela::Rede: DesenharRede(); break;
        case Tela::Perfil: DesenharPerfil(); break;
        case Tela::Loja: DesenharLoja(); break;
        case Tela::Emuladores: DesenharEmuladores(); break;
        case Tela::Roms: DesenharRoms(); break;
        case Tela::Otimizacao: DesenharOtimizacao(); break;
    }
    if (!g_aviso.empty()) {
        RetanguloRedondo(290, 250, 700, 210, 18, RGB(8, 14, 40));
        Contorno(290, 250, 700, 210, TemaAtual().cuboClaro, 3);
        TextoQuebrado(330, 285, 620, 120, g_aviso, 24, RGB(255, 255, 255), false);
        Texto(640, 410, L"Enter / Esc para fechar", 17, RGB(170, 195, 235),
              false, TA_CENTER);
    }
}

// Ao entrar em qualquer jogo, os 60 FPS ligam sozinhos.
void Ativar60FPS() {
    g_cfg.metaFps = 60;
    g_cfg.modoDesempenho = "Máximo 60";
    g_cfg.vsync = true;
    g_cfg.framePacing = true;
    g_cfg.cacheShaders = true;
    g_cfg.mostrarFps = true;
    g_cfg.dlss5Nativo = true;
    SetTimer(g_janela, 1, 1000 / 60, nullptr);
    SalvarTudo();
}

void Confirmar() {
    Som(880);
    if (!g_aviso.empty()) { g_aviso.clear(); return; }
    switch (g_tela) {
        case Tela::Inicio:
            if (g_selecao == 0) IrPara(Tela::Browser);
            else if (g_selecao == 1) IrPara(Tela::Config);
            else if (g_selecao == 2) IrPara(Tela::Biblioteca);
            else if (g_selecao == 3) IrPara(Tela::Loja);
            else if (g_selecao == 4) { AtualizarEmuladores(); IrPara(Tela::Emuladores); }
            else if (g_selecao == 5) IrPara(Tela::Otimizacao);
            else if (g_selecao == 6) IrPara(Tela::Favoritos);
            else if (g_selecao == 7) { g_pastaAtual = g_base; IrPara(Tela::Arquivos); }
            else if (g_selecao == 8) IrPara(Tela::Rede);
            else if (g_selecao == 9) IrPara(Tela::Perfil);
            else PostMessageW(g_janela, WM_CLOSE, 0, 0);
            break;
        case Tela::Browser:
            if (g_selecao == 0) IrPara(Tela::Biblioteca);
            else if (g_selecao == 1) IrPara(Tela::Perfil);
            else if (g_selecao == 2) {
                g_pastaAtual = (fs::path(g_base) / "Jogos").string();
                IrPara(Tela::Arquivos);
            } else Aviso(L"Sem disco no leitor. Coloque um disco ou abra um jogo da biblioteca.");
            break;
        case Tela::Biblioteca:
        case Tela::Favoritos: {
            auto idx = JogosVisiveis(g_tela == Tela::Favoritos);
            if (g_selecao < static_cast<int>(idx.size())) {
                const dash::Jogo& j = g_jogos[idx[g_selecao]];
                Ativar60FPS();
                Aviso(L"Abrindo " + Largo(j.nome) + L" (" + Largo(j.tipo) +
                      L")...\n\n60 FPS ativado automaticamente, com DLSS 5 "
                      L"nativo ligado.\n\nNo Xbox 360 desbloqueado aqui abre "
                      L"o jogo. No PC esta é a prévia da dash, o jogo não roda aqui.");
            }
            break;
        }
        case Tela::Arquivos:
            if (g_selecao < static_cast<int>(g_arquivos.size()) &&
                g_arquivoEhPasta[g_selecao]) {
                g_pastaAtual = (fs::path(g_pastaAtual) / g_arquivos[g_selecao]).string();
                g_selecao = 0;
                ListarArquivos();
            } else if (g_selecao < static_cast<int>(g_arquivos.size())) {
                Aviso(L"Arquivo: " + Largo(g_arquivos[g_selecao]));
            }
            break;
        case Tela::Config:
            SalvarTudo();
            if (g_selecao == 7) IrPara(Tela::Inicio);
            else Aviso(L"Configuração salva. Use ← → para trocar o valor.");
            break;
        case Tela::Loja: {
            auto itens = dash::CatalogoLoja();
            if (g_selecao >= static_cast<int>(itens.size())) break;
            const std::string id = itens[g_selecao].id;
            if (id == "tema-ps5") g_cfg.tema = "PS5";
            else if (id == "tema-azul-ps2") g_cfg.tema = "Azul PS2";
            else if (id == "tema-verde-xbox") g_cfg.tema = "Verde Xbox";
            else if (id == "tema-preto") g_cfg.tema = "Preto";
            else if (id == "preset-ultra60") {
                g_cfg.metaFps = 60; g_cfg.modoDesempenho = "Máximo 60";
                g_cfg.resolucaoInterna = "1080p";
                g_cfg.framePacing = g_cfg.cacheShaders = g_cfg.vsync = true;
            } else if (id == "preset-equilibrado") {
                g_cfg.metaFps = 60; g_cfg.modoDesempenho = "Equilibrado";
                g_cfg.resolucaoInterna = "720p";
                g_cfg.framePacing = g_cfg.cacheShaders = true;
            } else if (id == "preset-maximo") {
                g_cfg.metaFps = 120; g_cfg.modoDesempenho = "Máximo 120";
                g_cfg.resolucaoInterna = "1440p";
                g_cfg.framePacing = g_cfg.cacheShaders = true;
            }
            dash::LojaInstalar(g_cfg, id);
            SalvarTudo();
            SetTimer(g_janela, 1, 1000 / g_cfg.metaFps, nullptr);
            Aviso(Largo(itens[g_selecao].nome) + L" instalado e aplicado.");
            break;
        }
        case Tela::Emuladores: {
            g_sistemaAtual = g_selecao;
            auto sistemas = dash::SistemasEmuladores();
            g_roms = dash::ProcurarRoms(
                (fs::path(g_base) / "ROMs" / sistemas[g_sistemaAtual].id).string(),
                sistemas[g_sistemaAtual]);
            IrPara(Tela::Roms);
            break;
        }
        case Tela::Roms: {
            if (g_selecao >= static_cast<int>(g_roms.size())) break;
            auto sistemas = dash::SistemasEmuladores();
            const auto& sistema = sistemas[g_sistemaAtual];
            std::string exe = dash::AcharEmulador(
                (fs::path(g_base) / "Emuladores").string(), sistema);
            if (exe.empty()) {
                Aviso(L"Falta o emulador " + Largo(sistema.emulador) +
                      L".\n\nColoque o programa dele dentro da pasta Emuladores/" +
                      Largo(sistema.id) + L" e aperte F5. O jogo já está na lista.");
            } else {
                Ativar60FPS();
                std::wstring args = L"\"" + Largo(g_roms[g_selecao].caminho) + L"\"";
                ShellExecuteW(nullptr, L"open", Largo(exe).c_str(), args.c_str(),
                              Largo(fs::path(exe).parent_path().string()).c_str(),
                              SW_SHOWNORMAL);
                Aviso(L"Abrindo " + Largo(g_roms[g_selecao].nome) + L" no " +
                      Largo(sistema.emulador) +
                      L"...\n\n60 FPS ativado automaticamente, com DLSS 5 "
                      L"nativo ligado.");
            }
            break;
        }
        case Tela::Otimizacao:
            if (g_selecao == 8) {
                g_cfg.metaFps = 60; g_cfg.modoDesempenho = "Máximo 60";
                g_cfg.resolucaoInterna = "1080p";
                g_cfg.framePacing = g_cfg.cacheShaders = g_cfg.vsync = true;
                g_cfg.mostrarFps = true;
                g_cfg.dlss5Nativo = true;
                SetTimer(g_janela, 1, 1000 / g_cfg.metaFps, nullptr);
                Aviso(L"Ajuste pronto Máximo 60 FPS aplicado e salvo, com DLSS 5 nativo ligado.");
            } else {
                Aviso(L"Use ← → para trocar o valor. Fica salvo na hora.");
            }
            SalvarTudo();
            break;
        default:
            break;
    }
    InvalidateRect(g_janela, nullptr, FALSE);
}

void Voltar() {
    Som(520);
    if (!g_aviso.empty()) { g_aviso.clear(); InvalidateRect(g_janela, nullptr, FALSE); return; }
    if (g_tela == Tela::Inicio) return;
    if (g_tela == Tela::Config || g_tela == Tela::Otimizacao) SalvarTudo();
    if (g_tela == Tela::Roms) { AtualizarEmuladores(); IrPara(Tela::Emuladores); return; }
    g_busca.clear();
    g_buscando = false;
    IrPara(Tela::Inicio);
}

void AlternarFavorito() {
    if (g_tela != Tela::Biblioteca && g_tela != Tela::Favoritos) return;
    auto idx = JogosVisiveis(g_tela == Tela::Favoritos);
    if (g_selecao >= static_cast<int>(idx.size())) return;
    dash::Jogo& j = g_jogos[idx[g_selecao]];
    j.favorito = !j.favorito;
    SalvarTudo();
    Som(j.favorito ? 990 : 440);
    if (g_tela == Tela::Favoritos)
        g_selecao = std::min(g_selecao, std::max(0, TotalItens() - 1));
    InvalidateRect(g_janela, nullptr, FALSE);
}

void TrocarValor(int delta) {
    if (g_tela == Tela::Otimizacao) {
        auto gira = [](const std::string& atual, std::vector<std::string> opcoes, int d) {
            int i = 0;
            for (int k = 0; k < static_cast<int>(opcoes.size()); ++k)
                if (opcoes[k] == atual) i = k;
            return opcoes[dash::MoverSelecao(i, d, static_cast<int>(opcoes.size()))];
        };
        switch (g_selecao) {
            case 0: {
                int metas[] = {30, 60, 120};
                int i = g_cfg.metaFps == 30 ? 0 : (g_cfg.metaFps == 120 ? 2 : 1);
                g_cfg.metaFps = metas[dash::MoverSelecao(i, delta, 3)];
                SetTimer(g_janela, 1, 1000 / g_cfg.metaFps, nullptr);
                break;
            }
            case 1: g_cfg.modoDesempenho = gira(g_cfg.modoDesempenho,
                        {"Equilibrado", "Máximo 60", "Máximo 120"}, delta); break;
            case 2: g_cfg.vsync = !g_cfg.vsync; break;
            case 3: g_cfg.resolucaoInterna = gira(g_cfg.resolucaoInterna,
                        {"Nativa", "720p", "1080p", "1440p"}, delta); break;
            case 4: g_cfg.framePacing = !g_cfg.framePacing; break;
            case 5: g_cfg.cacheShaders = !g_cfg.cacheShaders; break;
            case 6: g_cfg.mostrarFps = !g_cfg.mostrarFps; break;
            case 7: g_cfg.dlss5Nativo = !g_cfg.dlss5Nativo; break;
            default: break;
        }
        SalvarTudo();
        Som(700);
        InvalidateRect(g_janela, nullptr, FALSE);
        return;
    }
    if (g_tela != Tela::Config) return;
    auto gira = [](const std::string& atual, std::vector<std::string> opcoes, int d) {
        int i = 0;
        for (int k = 0; k < static_cast<int>(opcoes.size()); ++k)
            if (opcoes[k] == atual) i = k;
        return opcoes[dash::MoverSelecao(i, d, static_cast<int>(opcoes.size()))];
    };
    switch (g_selecao) {
        case 0: g_cfg.idioma = gira(g_cfg.idioma, {"Português (Brasil)"}, delta); break;
        case 1: g_cfg.tela = gira(g_cfg.tela, {"16:9", "4:3"}, delta); break;
        case 2: g_cfg.video = gira(g_cfg.video, {"480p", "720p", "1080p"}, delta); break;
        case 3: g_cfg.tema = gira(g_cfg.tema, {"PS5", "Azul PS2", "Verde Xbox", "Preto"}, delta); break;
        case 4: g_cfg.somMenu = !g_cfg.somMenu; break;
        case 5: g_cfg.portaFtp = std::max(1, std::min(65535, g_cfg.portaFtp + delta)); break;
        case 6: g_cfg.portaHttp = std::max(1, std::min(65535, g_cfg.portaHttp + delta)); break;
        default: break;
    }
    SalvarTudo();
    Som(700);
    InvalidateRect(g_janela, nullptr, FALSE);
}

void Mover(int dx, int dy) {
    int total = TotalItens();
    if (total <= 0) return;
    if (g_tela == Tela::Inicio) {
        g_selecao = dash::MoverSelecao(g_selecao, dx + dy, total);
    } else if (g_tela == Tela::Biblioteca || g_tela == Tela::Favoritos) {
        int novo = g_selecao + dx + dy;
        g_selecao = std::max(0, std::min(total - 1, novo));
    } else if (dy != 0) {
        g_selecao = dash::MoverSelecao(g_selecao, dy, total);
    }
    Som(660);
    InvalidateRect(g_janela, nullptr, FALSE);
}

void TelaCheia() {
    static bool cheia = false;
    static RECT antes = {0, 0, 1280, 720};
    DWORD estilo = GetWindowLongW(g_janela, GWL_STYLE);
    if (!cheia) {
        GetWindowRect(g_janela, &antes);
        SetWindowLongW(g_janela, GWL_STYLE, estilo & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(g_janela, HWND_TOP, 0, 0, GetSystemMetrics(SM_CXSCREEN),
                     GetSystemMetrics(SM_CYSCREEN), SWP_FRAMECHANGED);
    } else {
        SetWindowLongW(g_janela, GWL_STYLE, estilo | WS_OVERLAPPEDWINDOW);
        SetWindowPos(g_janela, nullptr, antes.left, antes.top,
                     antes.right - antes.left, antes.bottom - antes.top,
                     SWP_FRAMECHANGED | SWP_NOZORDER);
    }
    cheia = !cheia;
}

void Controle() {
    XINPUT_STATE estado;
    if (XInputGetState(0, &estado) != ERROR_SUCCESS) return;
    WORD botoes = estado.Gamepad.wButtons;
    WORD apertou = botoes & ~g_botoesAntes;
    g_botoesAntes = botoes;
    if (apertou & XINPUT_GAMEPAD_DPAD_UP) Mover(0, -1);
    if (apertou & XINPUT_GAMEPAD_DPAD_DOWN) Mover(0, 1);
    if (apertou & XINPUT_GAMEPAD_DPAD_LEFT) {
        if (g_tela == Tela::Config || g_tela == Tela::Otimizacao) TrocarValor(-1); else Mover(-1, 0);
    }
    if (apertou & XINPUT_GAMEPAD_DPAD_RIGHT) {
        if (g_tela == Tela::Config || g_tela == Tela::Otimizacao) TrocarValor(1); else Mover(1, 0);
    }
    if (apertou & XINPUT_GAMEPAD_A) Confirmar();
    if (apertou & XINPUT_GAMEPAD_B) Voltar();
    if (apertou & XINPUT_GAMEPAD_Y) AlternarFavorito();
}

LRESULT CALLBACK JanelaProc(HWND janela, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            SetTimer(janela, 1, 1000 / g_cfg.metaFps, nullptr);
            g_ultimoSegundo = GetTickCount();
            return 0;
        case WM_TIMER: {
            ++g_quadro;
            ++g_framesContados;
            DWORD agoraMs = GetTickCount();
            if (agoraMs - g_ultimoSegundo >= 1000) {
                g_fpsAtual = g_framesContados;
                g_framesContados = 0;
                g_ultimoSegundo = agoraMs;
            }
            Controle();
            InvalidateRect(janela, nullptr, FALSE);
            return 0;
        }
        case WM_KEYDOWN:
            if (g_buscando) {
                if (wp == VK_RETURN) g_buscando = false;
                else if (wp == VK_ESCAPE) { g_busca.clear(); g_buscando = false; g_selecao = 0; }
                else if (wp == VK_BACK && !g_busca.empty()) { g_busca.pop_back(); g_selecao = 0; }
                InvalidateRect(janela, nullptr, FALSE);
                return 0;
            }
            if (wp == VK_OEM_2 && (g_tela == Tela::Biblioteca || g_tela == Tela::Favoritos)) {
                g_buscando = true;
                InvalidateRect(janela, nullptr, FALSE);
                return 0;
            }
            switch (wp) {
                case VK_UP: case 'W': Mover(0, -1); break;
                case VK_DOWN: case 'S': Mover(0, 1); break;
                case VK_LEFT: case 'A':
                    if (g_tela == Tela::Config || g_tela == Tela::Otimizacao) TrocarValor(-1); else Mover(-1, 0);
                    break;
                case VK_RIGHT: case 'D':
                    if (g_tela == Tela::Config || g_tela == Tela::Otimizacao) TrocarValor(1); else Mover(1, 0);
                    break;
                case VK_RETURN: case VK_SPACE: Confirmar(); break;
                case VK_ESCAPE: Voltar(); break;
                case VK_F11: TelaCheia(); break;
                case VK_TAB:
                    if (g_tela == Tela::Biblioteca || g_tela == Tela::Favoritos) {
                        g_ordenacao = (g_ordenacao + 1) % 3;
                        g_selecao = 0;
                        InvalidateRect(janela, nullptr, FALSE);
                    }
                    break;
                case VK_BACK:
                    if (!g_busca.empty()) {
                        g_busca.pop_back();
                        g_selecao = 0;
                    } else if (g_tela == Tela::Arquivos) {
                        fs::path pai = fs::path(g_pastaAtual).parent_path();
                        if (!pai.empty()) {
                            g_pastaAtual = pai.string();
                            g_selecao = 0;
                            ListarArquivos();
                        }
                    }
                    InvalidateRect(janela, nullptr, FALSE);
                    break;
                case 'F': AlternarFavorito(); break;
                case VK_F5:
                    CarregarTudo();
                    g_selecao = 0;
                    InvalidateRect(janela, nullptr, FALSE);
                    break;
            }
            return 0;
        case WM_CHAR:
            if (g_buscando && wp >= 32 && wp < 127) {
                g_busca += static_cast<char>(wp);
                g_selecao = 0;
                InvalidateRect(janela, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEMOVE: {
            int mx = static_cast<int>((LOWORD(lp) - g_deslocX) / g_escala);
            int my = static_cast<int>((HIWORD(lp) - g_deslocY) / g_escala);
            for (auto& c : g_clicaveis) {
                if (mx >= c.x && mx < c.x + c.w && my >= c.y && my < c.y + c.h &&
                    c.indice != g_selecao) {
                    g_selecao = c.indice;
                    InvalidateRect(janela, nullptr, FALSE);
                    break;
                }
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int mx = static_cast<int>((LOWORD(lp) - g_deslocX) / g_escala);
            int my = static_cast<int>((HIWORD(lp) - g_deslocY) / g_escala);
            for (auto& c : g_clicaveis) {
                if (mx >= c.x && mx < c.x + c.w && my >= c.y && my < c.y + c.h) {
                    if (c.indice == g_selecao) Confirmar();
                    else {
                        g_selecao = c.indice;
                        Som(660);
                        InvalidateRect(janela, nullptr, FALSE);
                    }
                    break;
                }
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(janela, &ps);
            RECT area;
            GetClientRect(janela, &area);
            int w = area.right - area.left, h = area.bottom - area.top;
            if (w != g_memLargura || h != g_memAltura) {
                if (g_memBmp) DeleteObject(g_memBmp);
                if (g_memDC) DeleteDC(g_memDC);
                g_memDC = CreateCompatibleDC(hdc);
                g_memBmp = CreateCompatibleBitmap(hdc, w, h);
                SelectObject(g_memDC, g_memBmp);
                g_memLargura = w;
                g_memAltura = h;
            }
            g_escala = std::min(w / 1280.0, h / 720.0);
            g_deslocX = static_cast<int>((w - 1280 * g_escala) / 2);
            g_deslocY = static_cast<int>((h - 720 * g_escala) / 2);
            RECT tudo{0, 0, w, h};
            FillRect(g_memDC, &tudo, Pincel(RGB(0, 0, 0)));
            g_dc = g_memDC;
            Desenhar();
            BitBlt(hdc, 0, 0, w, h, g_memDC, 0, 0, SRCCOPY);
            EndPaint(janela, &ps);
            return 0;
        }
        case WM_DESTROY:
            SalvarTudo();
            KillTimer(janela, 1);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(janela, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instancia, HINSTANCE, LPWSTR, int mostrar) {
    Gdiplus::GdiplusStartupInput entradaGdi;
    ULONG_PTR tokenGdi = 0;
    Gdiplus::GdiplusStartup(&tokenGdi, &entradaGdi, nullptr);
    CarregarTudo();
    // Artes de fundo (pasta fundos): inicial + uma por tipo de jogo.
    const wchar_t* arquivos[5] = {L"fundo-ps5.jpg", L"jogo-corrida.jpg",
                                  L"jogo-oeste.jpg", L"jogo-futebol.jpg",
                                  L"jogo-espacial.jpg"};
    const wchar_t* pastas[4] = {L"fundos/", L"../fundos/", L"../../fundos/",
                                L"../../../fundos/"};
    for (int i = 0; i < 5; ++i) {
        for (const wchar_t* pasta : pastas) {
            std::wstring caminho = std::wstring(pasta) + arquivos[i];
            auto* img = new Gdiplus::Image(caminho.c_str());
            if (img->GetLastStatus() == Gdiplus::Ok) { g_fundos[i] = img; break; }
            delete img;
        }
    }
    WNDCLASSW classe{};
    classe.lpfnWndProc = JanelaProc;
    classe.hInstance = instancia;
    classe.lpszClassName = L"SuperDash360";
    classe.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&classe);
    g_janela = CreateWindowExW(0, L"SuperDash360",
                               L"SuperDash 360 - Ivanaelson",
                               WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                               1280, 760, nullptr, nullptr, instancia, nullptr);
    if (!g_janela) return 1;
    ShowWindow(g_janela, mostrar);
    UpdateWindow(g_janela);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
