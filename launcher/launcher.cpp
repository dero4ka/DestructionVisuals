// Destruction Visuals Launcher v0.3 (GUI)
// Универсальный установщик паков для Java Edition.
// Build (MinGW):
//   x86_64-w64-mingw32-g++ -std=c++17 -O2 -static -mwindows -o DestructionVisuals.exe launcher.cpp
//       -lgdiplus -lgdi32 -lshell32 -lole32 -lcomdlg32 -luuid

#include <windows.h>
#include <gdiplus.h>
#include <shlobj.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace Gdiplus;
namespace fs = std::filesystem;

// ---- Версия Minecraft: поменяй под свою ----
// 1.21.4: data = 61, resource = 46
constexpr int DATA_PACK_FORMAT = 61;
constexpr int RESOURCE_PACK_FORMAT = 46;

static const std::string PACK_NAME = "DestructionVisuals";
static const std::string PACK_TITLE = "Destruction Visuals";

// ---- Глобальное состояние ----
static fs::path g_mc;        // папка игры (.minecraft или любая другая)
static fs::path g_launcher;  // путь к лаунчеру (пусто = автопоиск официального)
static std::vector<fs::path> g_worlds;
static size_t g_world = 0;

// =====================================================================
//  Утилиты
// =====================================================================

static std::string toUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static std::wstring fromUtf8(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

static fs::path appDataDir() {
    const wchar_t* appdata = _wgetenv(L"APPDATA");
    return fs::path(appdata ? appdata : L".");
}

static bool writeFile(const fs::path& path, const std::string& content) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << content;
    return true;
}

static std::string readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// ---- Конфиг ----

static fs::path configPath() { return appDataDir() / L"DestructionVisuals" / L"config.ini"; }

static void saveConfig() {
    writeFile(configPath(), "mc=" + toUtf8(g_mc.wstring()) + "\nlauncher=" + toUtf8(g_launcher.wstring()) + "\n");
}

static void loadConfig() {
    std::istringstream in(readFile(configPath()));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("mc=", 0) == 0 && line.size() > 3) g_mc = fs::path(fromUtf8(line.substr(3)));
        if (line.rfind("launcher=", 0) == 0 && line.size() > 9) g_launcher = fs::path(fromUtf8(line.substr(9)));
    }
}

// ZIP_BEGIN
// ---- Мини-zip (без сжатия), чтобы не тянуть библиотеки ----

using FileList = std::vector<std::pair<std::string, std::string>>;

static uint32_t crc32of(const std::string& d) {
    static uint32_t t[256];
    static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        init = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (unsigned char b : d) c = t[(c ^ b) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static void p16(std::string& s, uint16_t v) { s.push_back((char)(v & 0xFF)); s.push_back((char)((v >> 8) & 0xFF)); }
static void p32(std::string& s, uint32_t v) { for (int i = 0; i < 4; i++) s.push_back((char)((v >> (8 * i)) & 0xFF)); }

static bool writeZip(const fs::path& out, const FileList& files) {
    std::string body, cd;
    for (auto& f : files) {
        uint32_t crc = crc32of(f.second), off = (uint32_t)body.size(), sz = (uint32_t)f.second.size();
        uint16_t nl = (uint16_t)f.first.size();
        p32(body, 0x04034b50); p16(body, 20); p16(body, 0x0800); p16(body, 0); p16(body, 0); p16(body, 0x5821);
        p32(body, crc); p32(body, sz); p32(body, sz); p16(body, nl); p16(body, 0);
        body += f.first; body += f.second;

        p32(cd, 0x02014b50); p16(cd, 20); p16(cd, 20); p16(cd, 0x0800); p16(cd, 0); p16(cd, 0); p16(cd, 0x5821);
        p32(cd, crc); p32(cd, sz); p32(cd, sz); p16(cd, nl); p16(cd, 0); p16(cd, 0); p16(cd, 0); p16(cd, 0);
        p32(cd, 0); p32(cd, off);
        cd += f.first;
    }
    std::string end;
    p32(end, 0x06054b50); p16(end, 0); p16(end, 0); p16(end, (uint16_t)files.size()); p16(end, (uint16_t)files.size());
    p32(end, (uint32_t)cd.size()); p32(end, (uint32_t)body.size()); p16(end, 0);

    std::error_code ec;
    fs::create_directories(out.parent_path(), ec);
    std::ofstream o(out, std::ios::binary);
    if (!o) return false;
    o << body << cd << end;
    return true;
}
// ZIP_END

// =====================================================================
//  Содержимое паков
// =====================================================================

static FileList datapackFiles() {
    FileList f;
    f.push_back({"pack.mcmeta",
        "{\n  \"pack\": {\n    \"pack_format\": " + std::to_string(DATA_PACK_FORMAT) +
        ",\n    \"description\": \"" + PACK_TITLE + " - particles\"\n  }\n}\n"});
    f.push_back({"data/minecraft/tags/function/tick.json", "{\n  \"values\": [\"destruction:tick\"]\n}\n"});
    f.push_back({"data/destruction/predicate/sprinting.json",
        R"({
  "condition": "minecraft:entity_properties",
  "entity": "this",
  "predicate": { "flags": { "is_sprinting": true } }
})"});
    f.push_back({"data/destruction/predicate/sneaking.json",
        R"({
  "condition": "minecraft:entity_properties",
  "entity": "this",
  "predicate": { "flags": { "is_sneaking": true } }
})"});
    f.push_back({"data/destruction/function/tick.mcfunction",
        "# Destruction Visuals: tick\n"
        "execute as @a at @s if predicate destruction:sprinting run function destruction:sprint_trail\n"
        "execute as @a at @s if predicate destruction:sneaking run function destruction:sneak_aura\n"});
    f.push_back({"data/destruction/function/sprint_trail.mcfunction",
        "particle minecraft:flame ~ ~0.1 ~ 0.15 0.02 0.15 0.01 4 normal\n"
        "particle minecraft:smoke ~ ~0.2 ~ 0.2 0.05 0.2 0.005 2 normal\n"
        "particle minecraft:lava ~ ~0.1 ~ 0.3 0.02 0.3 0 1 normal\n"});
    f.push_back({"data/destruction/function/sneak_aura.mcfunction",
        "particle minecraft:soul_fire_flame ~ ~0.05 ~ 0.4 0.02 0.4 0.005 3 normal\n"
        "particle minecraft:end_rod ~ ~1.0 ~ 0.3 0.6 0.3 0.01 1 normal\n"});
    return f;
}

static FileList resourcePackFiles() {
    FileList f;
    f.push_back({"pack.mcmeta",
        "{\n  \"pack\": {\n    \"pack_format\": " + std::to_string(RESOURCE_PACK_FORMAT) +
        ",\n    \"description\": \"\u00a7c" + PACK_TITLE + "\u00a7r - visuals\"\n  }\n}\n"});
    f.push_back({"README.txt",
        "Свои PNG кидай сюда:\n"
        "  assets/minecraft/textures/particle/        - частицы\n"
        "  assets/minecraft/textures/gui/sprites/hud/ - HUD\n"});
    return f;
}

static bool writeFiles(const fs::path& root, const FileList& files) {
    bool ok = true;
    for (auto& f : files) ok &= writeFile(root / fs::path(fromUtf8(f.first)), f.second);
    return ok;
}

// =====================================================================
//  Установка
// =====================================================================

static bool installDatapack(const fs::path& world) {
    return writeFiles(world / "datapacks" / PACK_NAME, datapackFiles());
}

static bool installResourcePack(const fs::path& mc) {
    fs::path root = mc / "resourcepacks" / PACK_NAME;
    bool ok = writeFiles(root, resourcePackFiles());
    std::error_code ec;
    fs::create_directories(root / "assets/minecraft/textures/particle", ec);
    fs::create_directories(root / "assets/minecraft/textures/gui/sprites/hud", ec);
    return ok;
}

static bool enableResourcePack(const fs::path& mc) {
    fs::path optionsPath = mc / "options.txt";
    if (!fs::exists(optionsPath)) return false;

    const std::string entry = "\"file/" + PACK_NAME + "\"";
    std::istringstream in(readFile(optionsPath));
    std::ostringstream out;
    std::string line;
    bool found = false, changed = false;

    while (std::getline(in, line)) {
        if (line.rfind("resourcePacks:", 0) == 0) {
            found = true;
            if (line.find(entry) == std::string::npos) {
                size_t close = line.rfind(']'), open = line.find('[');
                if (close != std::string::npos && open != std::string::npos) {
                    bool empty = line.find_first_not_of(" ", open + 1) == close;
                    line.insert(close, (empty ? "" : ",") + entry);
                    changed = true;
                }
            }
        }
        out << line << "\n";
    }
    if (!found) {
        out << "resourcePacks:[\"vanilla\"," << entry << "]\n";
        changed = true;
    }
    if (changed) writeFile(optionsPath, out.str());
    return true;
}

static void uninstallAll(const fs::path& mc, const fs::path* world) {
    std::error_code ec;
    fs::remove_all(mc / "resourcepacks" / PACK_NAME, ec);
    if (world) fs::remove_all(*world / "datapacks" / PACK_NAME, ec);
    fs::path optionsPath = mc / "options.txt";
    if (fs::exists(optionsPath)) {
        std::string text = readFile(optionsPath);
        for (std::string e : {",\"file/" + PACK_NAME + "\"", "\"file/" + PACK_NAME + "\","}) {
            size_t p;
            while ((p = text.find(e)) != std::string::npos) text.erase(p, e.size());
        }
        writeFile(optionsPath, text);
    }
}

static std::vector<fs::path> listWorlds(const fs::path& mc) {
    std::vector<fs::path> worlds;
    fs::path saves = mc / "saves";
    std::error_code ec;
    if (!fs::exists(saves, ec)) return worlds;
    for (auto& e : fs::directory_iterator(saves, ec))
        if (e.is_directory()) worlds.push_back(e.path());
    return worlds;
}

static bool shellOpen(const fs::path& p) {
    return (INT_PTR)ShellExecuteW(nullptr, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32;
}

static bool launchGame() {
    std::error_code ec;
    if (!g_launcher.empty() && fs::exists(g_launcher, ec)) return shellOpen(g_launcher);
    if (const wchar_t* custom = _wgetenv(L"DV_LAUNCHER")) return shellOpen(custom);
    const wchar_t* candidates[] = {
        L"C:\\Program Files (x86)\\Minecraft Launcher\\MinecraftLauncher.exe",
        L"C:\\Program Files\\Minecraft Launcher\\MinecraftLauncher.exe"};
    for (auto* c : candidates)
        if (fs::exists(c, ec)) return shellOpen(c);
    return false;
}

// ---- Диалоги выбора ----

static bool pickFolder(HWND owner, const wchar_t* title, fs::path& out) {
    BROWSEINFOW bi = {};
    bi.hwndOwner = owner;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return false;
    wchar_t buf[MAX_PATH] = {};
    bool ok = SHGetPathFromIDListW(pidl, buf) != FALSE;
    CoTaskMemFree(pidl);
    if (ok) out = buf;
    return ok;
}

static bool pickExe(HWND owner, fs::path& out) {
    wchar_t buf[MAX_PATH] = L"";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"Лаунчер (*.exe;*.jar)\0*.exe;*.jar\0Все файлы\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Выбери лаунчер";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return false;
    out = buf;
    return true;
}

// =====================================================================
//  Интерфейс
// =====================================================================

static const int W = 940, H = 580;
static const RectF WORLD_RECT(100, 352, 216, 46);

struct Ember { float x, y, vx, vy, size, life, maxLife, phase; };
struct Btn { int id; RectF r; float hover; };

static HWND g_hwnd;
static std::vector<Ember> g_embers;
static std::vector<Btn> g_btns;
static std::wstring g_status = L"Готов к работе";
static bool g_statusOk = true;
static float g_time = 0;
static float g_mx = -1, g_my = -1;
static bool g_tracking = false;

static float frand() { return (float)std::rand() / (float)RAND_MAX; }
static BYTE A(float v) { return (BYTE)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

static void resetEmber(Ember& e, bool anywhere) {
    e.x = frand() * W;
    e.y = anywhere ? frand() * H : H + 10 + frand() * 40;
    e.vx = (frand() - 0.5f) * 0.4f;
    e.vy = -(0.4f + frand() * 1.3f);
    e.size = 1.2f + frand() * 3.2f;
    e.maxLife = 4.f + frand() * 6.f;
    e.life = anywhere ? frand() * e.maxLife : e.maxLife;
    e.phase = frand() * 6.28f;
}

static void roundRect(GraphicsPath& p, RectF r, float rad) {
    float d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    p.CloseFigure();
}

static void drawText(Graphics& g, const std::wstring& s, float px, int style, RectF r, Brush* brush,
                     StringAlignment h = StringAlignmentNear, StringAlignment v = StringAlignmentNear) {
    FontFamily ff(L"Segoe UI");
    Font f(&ff, px, style, UnitPixel);
    StringFormat sf;
    sf.SetAlignment(h);
    sf.SetLineAlignment(v);
    sf.SetTrimming(StringTrimmingEllipsisPath);
    sf.SetFormatFlags(StringFormatFlagsNoWrap);
    g.DrawString(s.c_str(), -1, &f, r, &sf, brush);
}

static void drawTextC(Graphics& g, const std::wstring& s, float px, int style, RectF r, Color c,
                      StringAlignment h = StringAlignmentNear, StringAlignment v = StringAlignmentNear) {
    SolidBrush b(c);
    drawText(g, s, px, style, r, &b, h, v);
}

static void glow(Graphics& g, float cx, float cy, float rx, float ry, Color c) {
    GraphicsPath p;
    p.AddEllipse(cx - rx, cy - ry, rx * 2, ry * 2);
    PathGradientBrush pb(&p);
    pb.SetCenterColor(c);
    Color sur(0, c.GetR(), c.GetG(), c.GetB());
    int n = 1;
    pb.SetSurroundColors(&sur, &n);
    g.FillPath(&pb, &p);
}

static void glassCard(Graphics& g, RectF r, float rad) {
    GraphicsPath p;
    roundRect(p, r, rad);
    SolidBrush fill(Color(16, 255, 255, 255));
    g.FillPath(&fill, &p);
    Pen border(Color(34, 255, 255, 255), 1.f);
    g.DrawPath(&border, &p);
}

static std::wstring worldName() {
    if (g_worlds.empty()) return L"миры не найдены";
    return g_worlds[g_world].filename().wstring();
}

static void setStatus(const std::wstring& s, bool ok) {
    g_status = s;
    g_statusOk = ok;
}

static void refreshWorlds() {
    g_worlds = listWorlds(g_mc);
    if (g_world >= g_worlds.size()) g_world = 0;
}

static const wchar_t* btnLabel(int id) {
    switch (id) {
        case 2: return L"Датапак";
        case 3: return L"Ресурспак";
        case 4: return L"Удалить";
        case 9: return L"Папка игры";
        case 10: return L"Лаунчер";
        case 11: return L"Экспорт zip";
        default: return L"";
    }
}

static void render(HDC hdc) {
    Bitmap bmp(W, H, PixelFormat32bppPARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);

    // --- фон ---
    LinearGradientBrush bg(Point(0, 0), Point(W, H), Color(255, 9, 8, 14), Color(255, 28, 9, 12));
    g.FillRectangle(&bg, 0, 0, W, H);
    float pulse = 0.5f + 0.5f * std::sin(g_time * 0.9f);
    glow(g, W - 140, H + 30, 600, 360, Color(A(95 + 35 * pulse), 255, 88, 28));
    glow(g, 140, -30, 400, 240, Color(A(50 + 25 * (1 - pulse)), 255, 40, 90));

    // --- угли ---
    for (auto& e : g_embers) {
        float k = e.life / e.maxLife;
        float a = (k < 0.2f ? k / 0.2f : 1.f) * (0.35f + 0.65f * (1 - k * 0.5f));
        SolidBrush halo(Color(A(a * 28), 255, 120, 40));
        g.FillEllipse(&halo, e.x - e.size * 3, e.y - e.size * 3, e.size * 6, e.size * 6);
        SolidBrush core(Color(A(a * 230), 255, 170 + (int)(e.size * 15) % 80, 70));
        g.FillEllipse(&core, e.x - e.size / 2, e.y - e.size / 2, e.size, e.size);
    }

    // --- заголовок ---
    drawTextC(g, L"DESTRUCTION", 50, FontStyleBold, RectF(46, 52, 520, 62), Color(255, 245, 245, 250));
    LinearGradientBrush tg(PointF(48, 104), PointF(330, 104), Color(255, 255, 150, 50), Color(255, 255, 50, 90));
    drawText(g, L"VISUALS", 50, FontStyleBold, RectF(46, 100, 520, 62), &tg);
    drawTextC(g, L"частицы · HUD · анимации   —   installer v0.3", 14, FontStyleRegular,
              RectF(50, 168, 520, 24), Color(150, 255, 255, 255));

    // --- правая карточка ---
    glassCard(g, RectF(420, 214, 472, 244), 18);
    drawTextC(g, L"Эффекты в паке", 18, FontStyleBold, RectF(448, 228, 400, 28), Color(255, 255, 255, 255));
    struct Row { const wchar_t* t; const wchar_t* s; Color c; };
    Row rows[] = {
        {L"Огненный след при беге", L"flame · smoke · lava", Color(255, 255, 120, 40)},
        {L"Душевая аура при приседании", L"soul fire · end rod", Color(255, 70, 210, 255)},
        {L"Ресурспак", L"заготовка под твои текстуры частиц и HUD", Color(255, 170, 170, 190)}};
    for (int i = 0; i < 3; ++i) {
        float y = 266 + i * 42;
        SolidBrush dotGlow(Color(50, rows[i].c.GetR(), rows[i].c.GetG(), rows[i].c.GetB()));
        g.FillEllipse(&dotGlow, 446.f, y + 3, 16.f, 16.f);
        SolidBrush dot(rows[i].c);
        g.FillEllipse(&dot, 450.f, y + 7, 8.f, 8.f);
        drawTextC(g, rows[i].t, 15, FontStyleBold, RectF(474, y, 400, 20), Color(235, 255, 255, 255));
        drawTextC(g, rows[i].s, 12, FontStyleRegular, RectF(474, y + 20, 400, 18), Color(130, 255, 255, 255));
    }
    Pen sep(Color(30, 255, 255, 255), 1.f);
    g.DrawLine(&sep, 448.f, 398.f, 864.f, 398.f);
    drawTextC(g, L"Игра:  " + g_mc.wstring(), 12, FontStyleRegular, RectF(448, 408, 416, 18), Color(150, 255, 255, 255));
    drawTextC(g, L"Лаунчер:  " + (g_launcher.empty() ? std::wstring(L"авто (официальный)") : g_launcher.wstring()),
              12, FontStyleRegular, RectF(448, 430, 416, 18), Color(150, 255, 255, 255));

    // --- кнопки ---
    for (auto& b : g_btns) {
        float h = b.hover;
        if (b.id == 1) {
            if (h > 0.01f) {
                GraphicsPath gp;
                roundRect(gp, RectF(b.r.X - 6, b.r.Y - 6, b.r.Width + 12, b.r.Height + 12), 20);
                SolidBrush gl(Color(A(60 * h), 255, 90, 30));
                g.FillPath(&gl, &gp);
            }
            GraphicsPath p;
            roundRect(p, b.r, 14);
            LinearGradientBrush gb(PointF(b.r.X, b.r.Y), PointF(b.r.X + b.r.Width, b.r.Y + b.r.Height),
                                   Color(255, 255, A(140 + 30 * h), 40), Color(255, 235, 35, A(70 + 20 * h)));
            g.FillPath(&gb, &p);
            drawTextC(g, L"ИГРАТЬ", 22, FontStyleBold, b.r, Color(255, 255, 255, 255),
                      StringAlignmentCenter, StringAlignmentCenter);
        } else if ((b.id >= 2 && b.id <= 4) || b.id >= 9) {
            GraphicsPath p;
            roundRect(p, b.r, 12);
            SolidBrush f(Color(A(14 + 30 * h), 255, 255, 255));
            g.FillPath(&f, &p);
            Pen pen(Color(A(34 + 60 * h), 255, 255, 255), 1.f);
            g.DrawPath(&pen, &p);
            drawTextC(g, btnLabel(b.id), 13, FontStyleBold, b.r, Color(255, 245, 245, 250),
                      StringAlignmentCenter, StringAlignmentCenter);
        } else if (b.id == 5 || b.id == 6) {
            GraphicsPath p;
            roundRect(p, b.r, 12);
            SolidBrush f(Color(A(14 + 30 * h), 255, 255, 255));
            g.FillPath(&f, &p);
            Pen pen(Color(A(34 + 60 * h), 255, 255, 255), 1.f);
            g.DrawPath(&pen, &p);
            float cx = b.r.X + b.r.Width / 2, cy = b.r.Y + b.r.Height / 2, d = b.id == 5 ? -1.f : 1.f;
            Pen ar(Color(255, 255, 255, 255), 2.f);
            ar.SetStartCap(LineCapRound);
            ar.SetEndCap(LineCapRound);
            g.DrawLine(&ar, cx - 3 * d, cy - 7, cx + 3 * d, cy);
            g.DrawLine(&ar, cx + 3 * d, cy, cx - 3 * d, cy + 7);
        } else if (b.id == 7 || b.id == 8) {
            SolidBrush f(Color(A(b.id == 8 ? 20 + 200 * h : 14 + 40 * h), b.id == 8 ? 235 : 255,
                               b.id == 8 ? 40 : 255, b.id == 8 ? 60 : 255));
            g.FillEllipse(&f, b.r);
            Pen ar(Color(230, 255, 255, 255), 1.6f);
            float cx = b.r.X + b.r.Width / 2, cy = b.r.Y + b.r.Height / 2;
            if (b.id == 7) {
                g.DrawLine(&ar, cx - 5, cy + 3, cx + 5, cy + 3);
            } else {
                g.DrawLine(&ar, cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f);
                g.DrawLine(&ar, cx + 4.5f, cy - 4.5f, cx - 4.5f, cy + 4.5f);
            }
        }
    }

    // --- выбор мира ---
    glassCard(g, WORLD_RECT, 12);
    drawTextC(g, L"МИР", 10, FontStyleBold, RectF(112, 357, 100, 14), Color(120, 255, 255, 255));
    drawTextC(g, worldName(), 15, FontStyleBold, RectF(112, 370, 196, 24), Color(255, 255, 255, 255));

    // --- статус ---
    glassCard(g, RectF(48, 474, 844, 56), 16);
    SolidBrush sd(g_statusOk ? Color(255, 80, 220, 120) : Color(255, 255, 80, 80));
    g.FillEllipse(&sd, 70.f, 497.f, 10.f, 10.f);
    drawTextC(g, g_status, 15, FontStyleBold, RectF(92, 478, 780, 48),
              g_statusOk ? Color(255, 235, 255, 240) : Color(255, 255, 210, 210),
              StringAlignmentNear, StringAlignmentCenter);

    drawTextC(g, L"Работает с любой сборкой Java Edition  ·  укажи папку игры и лаунчер вручную  ·  /reload после датапака",
              12, FontStyleRegular, RectF(48, 544, 844, 22), Color(90, 255, 255, 255));

    Graphics scr(hdc);
    scr.DrawImage(&bmp, 0, 0);
}

static int hitTest(float x, float y) {
    for (size_t i = 0; i < g_btns.size(); ++i)
        if (g_btns[i].r.Contains(x, y)) return (int)i;
    return -1;
}

static void update() {
    g_time += 1.f / 60.f;
    for (auto& e : g_embers) {
        e.life -= 1.f / 60.f;
        e.x += e.vx + std::sin(g_time * 1.4f + e.phase) * 0.35f;
        e.y += e.vy;
        if (e.life <= 0 || e.y < -20) resetEmber(e, false);
    }
    int hit = hitTest(g_mx, g_my);
    for (size_t i = 0; i < g_btns.size(); ++i) {
        float target = ((int)i == hit) ? 1.f : 0.f;
        g_btns[i].hover += (target - g_btns[i].hover) * 0.22f;
    }
}

// --- действия ---

static void actDatapack() {
    if (g_worlds.empty()) { setStatus(L"Сначала создай мир в Minecraft (или выбери другую папку игры)", false); return; }
    if (installDatapack(g_worlds[g_world]))
        setStatus(L"Датапак установлен в «" + worldName() + L"». В игре напиши /reload", true);
    else
        setStatus(L"Не удалось записать датапак", false);
}

static void actResource() {
    if (!installResourcePack(g_mc)) { setStatus(L"Не удалось установить ресурспак", false); return; }
    if (!enableResourcePack(g_mc))
        setStatus(L"Ресурспак установлен, но options.txt не найден. Запусти игру один раз и повтори", false);
    else
        setStatus(L"Ресурспак установлен и включён (закрой игру перед установкой)", true);
}

static void actPlay() {
    if (!g_worlds.empty()) installDatapack(g_worlds[g_world]);
    installResourcePack(g_mc);
    enableResourcePack(g_mc);
    if (launchGame())
        setStatus(L"Паки установлены, запускаю лаунчер…", true);
    else
        setStatus(L"Паки установлены, но лаунчер не найден. Нажми «Лаунчер» и укажи его файл", false);
}

static void actUninstall() {
    uninstallAll(g_mc, g_worlds.empty() ? nullptr : &g_worlds[g_world]);
    setStatus(L"Destruction Visuals удалён", true);
}

static void actPickGameFolder() {
    fs::path p;
    if (!pickFolder(g_hwnd, L"Выбери папку игры (где лежат saves, resourcepacks, options.txt)", p)) return;
    g_mc = p;
    g_world = 0;
    refreshWorlds();
    saveConfig();
    std::error_code ec;
    bool looksRight = fs::exists(g_mc / "saves", ec) || fs::exists(g_mc / "options.txt", ec);
    if (looksRight)
        setStatus(L"Папка игры выбрана, найдено миров: " + std::to_wstring(g_worlds.size()), true);
    else
        setStatus(L"Папка выбрана, но saves и options.txt не найдены. Проверь, что это папка игры", false);
}

static void actPickLauncher() {
    fs::path p;
    if (!pickExe(g_hwnd, p)) return;
    g_launcher = p;
    saveConfig();
    setStatus(L"Лаунчер: " + g_launcher.filename().wstring(), true);
}

static void actExport() {
    fs::path dir;
    if (!pickFolder(g_hwnd, L"Куда сохранить zip-файлы паков?", dir)) return;
    bool a = writeZip(dir / "DestructionVisuals_datapack.zip", datapackFiles());
    bool b = writeZip(dir / "DestructionVisuals_resourcepack.zip", resourcePackFiles());
    if (a && b)
        setStatus(L"Готово: DestructionVisuals_datapack.zip и DestructionVisuals_resourcepack.zip в " + dir.wstring(), true);
    else
        setStatus(L"Не удалось сохранить zip. Проверь права на папку", false);
}

static void onClick(int id) {
    size_t n = g_worlds.size();
    switch (id) {
        case 1: actPlay(); break;
        case 2: actDatapack(); break;
        case 3: actResource(); break;
        case 4: actUninstall(); break;
        case 5: if (n) g_world = (g_world + n - 1) % n; break;
        case 6: if (n) g_world = (g_world + 1) % n; break;
        case 7: ShowWindow(g_hwnd, SW_MINIMIZE); break;
        case 8: DestroyWindow(g_hwnd); break;
        case 9: actPickGameFolder(); break;
        case 10: actPickLauncher(); break;
        case 11: actExport(); break;
    }
}

static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER:
            update();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            render(hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            g_mx = (float)(short)LOWORD(lp);
            g_my = (float)(short)HIWORD(lp);
            if (!g_tracking) {
                TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&t);
                g_tracking = true;
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            g_mx = g_my = -1;
            g_tracking = false;
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) {
                bool hand = hitTest(g_mx, g_my) >= 0 || WORLD_RECT.Contains(g_mx, g_my);
                SetCursor(LoadCursor(nullptr, hand ? IDC_HAND : IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN: {
            float x = (float)(short)LOWORD(lp), y = (float)(short)HIWORD(lp);
            int hit = hitTest(x, y);
            if (hit >= 0) {
                onClick(g_btns[hit].id);
            } else if (WORLD_RECT.Contains(x, y)) {
                refreshWorlds();
                setStatus(L"Список миров обновлён", true);
            } else if (y < 70) {
                ReleaseCapture();
                SendMessage(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            }
            return 0;
        }
        case WM_DESTROY:
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    std::srand((unsigned)std::time(nullptr));
    OleInitialize(nullptr);

    GdiplusStartupInput gsi;
    ULONG_PTR token;
    GdiplusStartup(&token, &gsi, nullptr);

    g_mc = appDataDir() / L".minecraft";
    loadConfig();
    refreshWorlds();
    std::error_code ec;
    if (!fs::exists(g_mc, ec)) setStatus(L"Папка игры не найдена. Нажми «Папка игры» и укажи её", false);

    g_embers.resize(90);
    for (auto& e : g_embers) resetEmber(e, true);

    g_btns = {
        {1, RectF(48, 214, 320, 64), 0},   {2, RectF(48, 292, 100, 46), 0},  {3, RectF(158, 292, 100, 46), 0},
        {4, RectF(268, 292, 100, 46), 0},  {5, RectF(48, 352, 46, 46), 0},   {6, RectF(322, 352, 46, 46), 0},
        {7, RectF(W - 92, 16, 28, 28), 0}, {8, RectF(W - 52, 16, 28, 28), 0},
        {9, RectF(48, 412, 100, 46), 0},   {10, RectF(158, 412, 100, 46), 0}, {11, RectF(268, 412, 100, 46), 0}};

    WNDCLASSW wc = {};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"DVLauncher";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    int sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2, sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;
    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"DVLauncher", L"Destruction Visuals", WS_POPUP | WS_MINIMIZEBOX,
                             sx, sy, W, H, nullptr, nullptr, hInst, nullptr);
    SetWindowRgn(g_hwnd, CreateRoundRectRgn(0, 0, W + 1, H + 1, 28, 28), TRUE);
    ShowWindow(g_hwnd, SW_SHOW);
    SetTimer(g_hwnd, 1, 16, nullptr);

    MSG m;
    while (GetMessage(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessage(&m);
    }
    GdiplusShutdown(token);
    OleUninitialize();
    return 0;
}
