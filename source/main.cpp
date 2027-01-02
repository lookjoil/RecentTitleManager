#include <3ds.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

extern const u8 default_font_bin[];

static const int SCREEN_W = 400;
static const int SCREEN_H = 240;

struct Color { u8 r, g, b; };

static const Color COL_BG      = { 18,  22,  30 };
static const Color COL_WHITE   = { 240, 240, 240 };
static const Color COL_CYAN    = { 80, 220, 255 };
static const Color COL_GREEN   = { 80, 240, 120 };
static const Color COL_YELLOW  = { 255, 220,  60 };
static const Color COL_GRAY    = { 140, 150, 165 };
static const Color COL_RED     = { 255,  90,  90 };
static const Color COL_SEL_BG  = { 40,  55,  80 };
static const Color COL_WARN_BG = { 90,  25,  25 };

enum SortMode {
    SORT_RECENT = 0,
    SORT_NAME = 1,
    SORT_TID = 2,
    SORT_INSTALL = 3
};

enum UiLang {
    LANG_EN = 0,
    LANG_ZH = 1
};

static UiLang g_lang = LANG_ZH;
static bool g_hasSysFont = false;
static const char* LANG_CFG_PATH = "sdmc:/3ds/rtm_lang.ini";

struct UiStrings {
    const char* foundHdrFmt;
    const char* gamesHdrFmt;
    const char* sortNames[4];
    const char* sortMsgs[4];
    const char* noSdGames;
    const char* noMatchGames;
    const char* namePrefix;
    const char* delBaseHelp;
    const char* delUpdTag;
    const char* delCancelTag;
    const char* filterHelp;
    const char* mainHelp;
    const char* swkbdHint;
    const char* swkbdCancel;
    const char* swkbdSearch;
    const char* deletingMsg;
    const char* canceledMsg;
    const char* cachingMsg;
    const char* filterCleared;
    const char* noMatchFmt;
    const char* matchedFmt;
    const char* searchCancel;
    const char* launchingMsg;
    const char* langSwitched;
    const char* delTitleKeepTkt;
    const char* delUpdOk;
    const char* delDlcOk;
    const char* cleanLumaFail;
    const char* cleanLumaOk;
    const char* delAllOk;
    const char* delGameTktOk;
};

static const UiStrings STR_EN = {
    "Found (%d/%d) [%s] \"%s\"",
    "Games (%d/%d) [%s] %s",
    { "Recent", "Name", "ID", "Install" },
    { "Sorted by Recent Play.", "Sorted by Name.",
      "Sorted by Title ID.", "Sorted by Install Time." },
    "No SD Games Found.",
    "No Matching Games.",
    "Name:",
    "[X]All [Y]TitleTicket [A]Title",
    " [L]U", " [B]Cancel",
    "[A]Run [X]Del [L]Sort [R]Find [B]Clear",
    "[A]Run [X]Del [L]Sort [R]Find [SEL]Lang",
    "Keyword (or leave empty for ALL games)",
    "Cancel", "Search",
    "Deleting, please wait...",
    "Canceled.",
    "Caching names, please wait...",
    "Filter cleared.",
    "No matches: %s",
    "Matched %d game(s).",
    "Search canceled.",
    "Launching...",
    "Language switched to English",
    "Deleted Title (Ticket Kept)!",
    "Deleted Updates!",
    "Deleted DLC!",
    "Failed to clean Luma!",
    "Cleaned Luma!",
    "Deleted Game, Upd, DLC & Luma!",
    "Deleted Game & Ticket!"
};

static const UiStrings STR_ZH = {
    "搜索 (%d/%d) [%s] \"%s\"",
    "游戏 (%d/%d) [%s] %s",
    { "最近", "名称", "编号", "安装" },
    { "已按最近游玩排序", "已按名称排序",
      "已按编号排序", "已按安装时间排序" },
    "未检测到 SD 卡游戏。",
    "未找到匹配的游戏。",
    "名称:",
    "[X]全部 [Y]游戏+票据 [A]仅游戏",
    " [L]U", " [B]取消",
    "[A]启动 [X]删除 [L]排序 [R]搜索 [B]清除",
    "[A]启动 [X]删除 [L]排序 [R]搜索 [SEL]英/中",
    "输入关键词(留空显示全部)",
    "取消", "搜索",
    "正在删除，请稍候...",
    "已取消。",
    "正在缓存游戏名称，请稍候...",
    "已清除筛选。",
    "未找到匹配项: %s",
    "共匹配 %d 款游戏。",
    "已取消搜索。",
    "正在启动...",
    "界面语言已切换为简体中文",
    "已删除游戏（保留票据）！",
    "已删除更新补丁！",
    "已删除 DLC！",
    "清理 Luma 补丁失败！",
    "已清理 Luma 补丁！",
    "已彻底删除游戏/更新/DLC及Luma！",
    "已删除游戏及票据！"
};

inline const UiStrings& tr() {
    return (g_lang == LANG_ZH) ? STR_ZH : STR_EN;
}

void loadLangConfig() {
    FILE* f = fopen(LANG_CFG_PATH, "r");
    if (!f) return;
    char line[64];
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "EN")) g_lang = LANG_EN;
        else if (strstr(line, "ZH")) g_lang = LANG_ZH;
    }
    fclose(f);
}

void saveLangConfig() {
    mkdir("sdmc:/3ds", 0777);
    FILE* f = fopen(LANG_CFG_PATH, "w");
    if (!f) return;
    fprintf(f, "LANG=%s\n", (g_lang == LANG_ZH) ? "ZH" : "EN");
    fclose(f);
}
//2
void clearScreen(u8* fb, Color c) {
    if (!fb) return;
    for (int i = 0; i < SCREEN_W * SCREEN_H; ++i) {
        fb[i * 3 + 0] = c.b;
        fb[i * 3 + 1] = c.g;
        fb[i * 3 + 2] = c.r;
    }
}

void drawRect(u8* fb, int x, int y, int w, int h, Color c) {
    if (!fb) return;
    for (int dy = 0; dy < h; ++dy) {
        int py = y + dy;
        if (py < 0 || py >= SCREEN_H) continue;
        for (int dx = 0; dx < w; ++dx) {
            int px = x + dx;
            if (px < 0 || px >= SCREEN_W) continue;
            int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
            fb[idx + 0] = c.b;
            fb[idx + 1] = c.g;
            fb[idx + 2] = c.r;
        }
    }
}

inline void blendPixel(u8* fb, int px, int py, Color c, u8 a) {
    if (!fb || a == 0) return;
    if (px < 0 || px >= SCREEN_W || py < 0 || py >= SCREEN_H) return;
    int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
    if (a == 255) {
        fb[idx + 0] = c.b;
        fb[idx + 1] = c.g;
        fb[idx + 2] = c.r;
    } else {
        u32 inv = 255 - a;
        fb[idx + 0] = (u8)((c.b * a + fb[idx + 0] * inv) / 255);
        fb[idx + 1] = (u8)((c.g * a + fb[idx + 1] * inv) / 255);
        fb[idx + 2] = (u8)((c.r * a + fb[idx + 2] * inv) / 255);
    }
}

void drawSysGlyph(u8* fb, int dstX, int dstY,
                  const fontGlyphPos_s& gpos, Color c, float sc) {
    const u8* sheet =
        (const u8*)fontGetGlyphSheetTex(NULL, gpos.sheetIndex);
    if (!sheet) return;

    TGLP_s* tglp = fontGetGlyphInfo(NULL);
    int sheetW = tglp->sheetWidth;
    int sheetH = tglp->sheetHeight;
    if (sheetW <= 0 || sheetH <= 0) return;

    int srcX0 = (int)(gpos.texcoord.left * sheetW + 0.5f);
    int srcX1 = (int)(gpos.texcoord.right * sheetW + 0.5f);
    int srcY0 = (int)((1.0f - gpos.texcoord.top) * sheetH + 0.5f);
    int srcY1 = (int)((1.0f - gpos.texcoord.bottom) * sheetH + 0.5f);

    if (srcX0 > srcX1) std::swap(srcX0, srcX1);
    if (srcY0 > srcY1) std::swap(srcY0, srcY1);

    int gw = srcX1 - srcX0;
    int gh = srcY1 - srcY0;
    if (gw <= 0 || gh <= 0) return;

    int drawW = std::max(1, (int)(gw * sc + 0.5f));
    int drawH = std::max(1, (int)(gh * sc + 0.5f));

    static const u8 tileOrder[64] = {
         0,  1,  4,  5, 16, 17, 20, 21,
         2,  3,  6,  7, 18, 19, 22, 23,
         8,  9, 12, 13, 24, 25, 28, 29,
        10, 11, 14, 15, 26, 27, 30, 31,
        32, 33, 36, 37, 48, 49, 52, 53,
        34, 35, 38, 39, 50, 51, 54, 55,
        40, 41, 44, 45, 56, 57, 60, 61,
        42, 43, 46, 47, 58, 59, 62, 63
    };

    int tilesPerRow = sheetW / 8;
    for (int dy = 0; dy < drawH; ++dy) {
        int sy = srcY0 + (dy * gh) / drawH;
        if (sy < 0 || sy >= sheetH) continue;
        int ty = sy / 8, py = sy % 8;

        for (int dx = 0; dx < drawW; ++dx) {
            int sx = srcX0 + (dx * gw) / drawW;
            if (sx < 0 || sx >= sheetW) continue;
            int tx = sx / 8, px = sx % 8;

            int tileIdx = ty * tilesPerRow + tx;
            int inTile = tileOrder[py * 8 + px];
            u8 bVal = sheet[tileIdx * 32 + (inTile >> 1)];
            u8 a4 = (inTile & 1) ? (bVal >> 4) : (bVal & 0x0F);
            if (a4 > 0) {
                blendPixel(fb, dstX + dx, dstY + dy, c, a4 * 17);
            }
        }
    }
}

void drawAsciiFallbackChar(u8* fb, int x, int y, char ch, Color c) {
    const u8* glyph = default_font_bin + ((unsigned char)ch) * 8;
    for (int row = 0; row < 8; ++row) {
        u8 bits = glyph[row];
        int dy0 = (row * 3) / 2;
        int dy1 = ((row + 1) * 3) / 2;
        for (int col = 0; col < 8; ++col) {
            if (bits & (1 << (7 - col))) {
                int dx0 = (col * 3) / 2;
                int dx1 = ((col + 1) * 3) / 2;
                drawRect(fb, x + dx0, y + dy0,
                         dx1 - dx0, dy1 - dy0, c);
            }
        }
    }
}

void drawMedText(u8* fb, int x, int y, const std::string& text,
                 Color c, int maxX = SCREEN_W - 10) {
    if (!g_hasSysFont) {
        int curX = x;
        for (char ch : text) {
            if (curX + 12 > maxX) break;
            drawAsciiFallbackChar(fb, curX, y, ch, c);
            curX += 12;
        }
        return;
    }

    const float scale = 0.76f;
    TGLP_s* tglp = fontGetGlyphInfo(NULL);
    int baseOff = (int)(tglp->baselinePos * scale);
    const uint8_t* p = (const uint8_t*)text.c_str();
    float curX = (float)x;

    while (*p) {
        uint32_t cp = 0;
        ssize_t units = decode_utf8(&cp, p);
        if (units <= 0) { p++; continue; }
        p += units;
        if (cp == '\r' || cp == '\n') continue;

        int gIdx = fontGlyphIndexFromCodePoint(NULL, cp);
        fontGlyphPos_s gpos;
        fontCalcGlyphPos(&gpos, NULL, gIdx,
                         GLYPH_POS_CALC_VTXCOORD, scale, scale);

        float adv = gpos.xAdvance;
        if (adv <= 0.1f) adv = 12.0f * scale;
        if (curX + adv > maxX) break;

        int dx = (int)(curX + gpos.vtxcoord.left + 0.5f);
        int dy = y + baseOff + (int)(gpos.vtxcoord.top + 0.5f) - 17;
        drawSysGlyph(fb, dx, dy, gpos, c, scale);
        curX += adv;
    }
}

void drawSmallIcon(u8* fb, int dstX, int dstY,
                   const u16* iconData, bool hasIcon) {
    const int sz = 24;
    if (!hasIcon || !iconData) {
        drawRect(fb, dstX, dstY, sz, sz, { 55, 65, 85 });
        drawRect(fb, dstX + 2, dstY + 2, sz - 4, sz - 4, { 35, 42, 56 });
        return;
    }

    static const u8 tileOrder[64] = {
         0,  1,  4,  5, 16, 17, 20, 21,
         2,  3,  6,  7, 18, 19, 22, 23,
         8,  9, 12, 13, 24, 25, 28, 29,
        10, 11, 14, 15, 26, 27, 30, 31,
        32, 33, 36, 37, 48, 49, 52, 53,
        34, 35, 38, 39, 50, 51, 54, 55,
        40, 41, 44, 45, 56, 57, 60, 61,
        42, 43, 46, 47, 58, 59, 62, 63
    };

    for (int sy = 0; sy < sz; ++sy) {
        int py = dstY + sy;
        if (py < 0 || py >= SCREEN_H) continue;
        int ty = sy / 8, inY = sy % 8;

        for (int sx = 0; sx < sz; ++sx) {
            int px = dstX + sx;
            if (px < 0 || px >= SCREEN_W) continue;
            int tx = sx / 8, inX = sx % 8;

            int tileIdx = ty * 3 + tx;
            int inTile = tileOrder[inY * 8 + inX];
            u16 c565 = iconData[tileIdx * 64 + inTile];

            u8 r = (u8)(((c565 >> 11) & 0x1F) * 255 / 31);
            u8 g = (u8)(((c565 >> 5)  & 0x3F) * 255 / 63);
            u8 b = (u8)(( c565        & 0x1F) * 255 / 31);

            int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
            fb[idx + 0] = b;
            fb[idx + 1] = g;
            fb[idx + 2] = r;
        }
    }
}
//3
std::string decodeUtf16LeToUtf8(const u8* raw, size_t maxChars) {
    std::string out;
    out.reserve(maxChars * 3);

    for (size_t i = 0; i < maxChars; ++i) {
        u16 ch = (u16)(raw[i * 2] | (raw[i * 2 + 1] << 8));
        if (ch == 0x0000) break;
        if (ch == '\n' || ch == '\r' || ch == '\t') {
            out.push_back(' ');
            continue;
        }

        u32 cp = ch;
        if (ch >= 0xD800 && ch <= 0xDBFF && (i + 1) < maxChars) {
            u16 lo = (u16)(raw[(i + 1) * 2] |
                           (raw[(i + 1) * 2 + 1] << 8));
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                cp = 0x10000 + (((u32)(ch - 0xD800) << 10) |
                                (u32)(lo - 0xDC00));
                i++;
            } else {
                continue;
            }
        } else if (ch >= 0xDC00 && ch <= 0xDFFF) {
            continue;
        }

        if (cp < 0x80) {
            out.push_back((char)cp);
        } else if (cp < 0x800) {
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back((char)(0xE0 | (cp >> 12)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else {
            out.push_back((char)(0xF0 | (cp >> 18)));
            out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
    }

    size_t first = out.find_first_not_of(' ');
    if (first == std::string::npos) return "";
    size_t last = out.find_last_not_of(' ');
    return out.substr(first, last - first + 1);
}

struct GameEntry {
    u64 titleId;
    int recentIndex;
    int installIndex;
    std::string titleIdStr;
    std::string name;
    bool hasCustomName;
    bool nameLoaded;
    bool iconLoaded;
    bool hasIcon;
    bool hasUpdate;
    bool hasDlc;
    bool hasLuma;
    bool lumaChecked;
    u16 smallIcon[24 * 24];
};

static const char* NAME_CACHE_PATH = "sdmc:/3ds/name_cache.txt";
static bool g_nameCacheDirty = false;

void saveNameCache(const std::vector<GameEntry>& games) {
    mkdir("sdmc:/3ds", 0777);
    FILE* f = fopen(NAME_CACHE_PATH, "w");
    if (!f) return;
    for (const auto& g : games) {
        if (g.nameLoaded && !g.hasCustomName &&
            !g.name.empty() && g.name != g.titleIdStr) {
            fprintf(f, "%s=%s\n",
                    g.titleIdStr.c_str(), g.name.c_str());
        }
    }
    fclose(f);
    g_nameCacheDirty = false;
}

bool loadGameSMDHInfo(u64 titleId, u16* outIcon,
                      std::string& outName) {
    u32 archParams[4] = {
        (u32)(titleId & 0xFFFFFFFF),
        (u32)(titleId >> 32),
        MEDIATYPE_SD, 0
    };
    u32 iconLowPath[5] = { 0, 0, 2, 0x6E6F6369, 0 };
    FS_Path aPath = { PATH_BINARY, sizeof(archParams), archParams };
    FS_Path fPath = { PATH_BINARY, sizeof(iconLowPath), iconLowPath };

    Handle fh = 0;
    Result res = FSUSER_OpenFileDirectly(
        &fh, ARCHIVE_SAVEDATA_AND_CONTENT,
        aPath, fPath, FS_OPEN_READ, 0);
    if (R_FAILED(res)) return false;

    static u8 smdhBuf[0x36C0];
    u32 bytesRead = 0;
    res = FSFILE_Read(fh, &bytesRead, 0, smdhBuf, 0x36C0);
    FSFILE_Close(fh);

    if (R_FAILED(res) || bytesRead != 0x36C0 ||
        memcmp(smdhBuf, "SMDH", 4) != 0) {
        return false;
    }

    memcpy(outIcon, smdhBuf + 0x2040, 0x480);

    static const int langPrio[] = {
        6, 11, 1, 0, 2, 3, 4, 5, 7, 8, 9, 10, 12, 13, 14, 15
    };

    for (int lang : langPrio) {
        const u8* slot = smdhBuf + 0x08 + lang * 0x200;
        std::string title = decodeUtf16LeToUtf8(slot, 0x40);
        if (!title.empty()) {
            outName = title;
            break;
        }
    }

    if (outName.empty()) {
        for (int lang : langPrio) {
            const u8* slot = smdhBuf + 0x08 + lang * 0x200 + 0x80;
            std::string title = decodeUtf16LeToUtf8(slot, 0x80);
            if (!title.empty()) {
                outName = title;
                break;
            }
        }
    }
    return true;
}

bool hasAnyUnloadedName(const std::vector<GameEntry>& games) {
    for (const auto& g : games) {
        if (!g.nameLoaded) return true;
    }
    return false;
}

void ensureAllSMDHLoaded(std::vector<GameEntry>& games) {
    for (auto& g : games) {
        if (!g.nameLoaded) {
            std::string smdhName;
            g.hasIcon = loadGameSMDHInfo(
                g.titleId, g.smallIcon, smdhName);
            if (!g.hasCustomName && !smdhName.empty()) {
                g.name = smdhName;
            }
            g.nameLoaded = true;
            g.iconLoaded = true;
            g_nameCacheDirty = true;
        }
    }
    if (g_nameCacheDirty) {
        saveNameCache(games);
    }
}

std::string toLowerAscii(const std::string& s) {
    std::string out = s;
    for (char& ch : out) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = (char)(ch - 'A' + 'a');
        }
    }
    return out;
}

void sortGameList(std::vector<GameEntry>& games, SortMode mode) {
    if (mode == SORT_RECENT) {
        std::sort(games.begin(), games.end(),
            [](const GameEntry& a, const GameEntry& b) {
                return a.recentIndex < b.recentIndex;
            });
    } else if (mode == SORT_NAME) {
        ensureAllSMDHLoaded(games);
        std::sort(games.begin(), games.end(),
            [](const GameEntry& a, const GameEntry& b) {
                std::string la = toLowerAscii(a.name);
                std::string lb = toLowerAscii(b.name);
                if (la != lb) return la < lb;
                return a.titleId < b.titleId;
            });
    } else if (mode == SORT_TID) {
        std::sort(games.begin(), games.end(),
            [](const GameEntry& a, const GameEntry& b) {
                return a.titleId < b.titleId;
            });
    } else if (mode == SORT_INSTALL) {
        std::sort(games.begin(), games.end(),
            [](const GameEntry& a, const GameEntry& b) {
                return a.installIndex < b.installIndex;
            });
    }
}

std::vector<GameEntry> buildFilteredGames(
    const std::vector<GameEntry>& allGames,
    const std::string& filterKw) {
    if (filterKw.empty()) return allGames;
    std::string lowerKw = toLowerAscii(filterKw);
    std::vector<GameEntry> filtered;
    for (const auto& g : allGames) {
        std::string lowerName = toLowerAscii(g.name);
        std::string lowerTid = toLowerAscii(g.titleIdStr);
        if (lowerName.find(lowerKw) != std::string::npos ||
            lowerTid.find(lowerKw) != std::string::npos) {
            filtered.push_back(g);
        }
    }
    return filtered;
}

bool promptSearchKeyword(std::string& outKw) {
    SwkbdState swkbd;
    char inputBuf[128] = { 0 };

    SwkbdType kbType = (g_lang == LANG_ZH)
        ? SWKBD_TYPE_NORMAL : SWKBD_TYPE_QWERTY;
    swkbdInit(&swkbd, kbType, 2, 64);
    swkbdSetHintText(&swkbd, tr().swkbdHint);
    swkbdSetInitialText(&swkbd, outKw.c_str());
    u32 feat = SWKBD_ALLOW_HOME | SWKBD_ALLOW_RESET | SWKBD_ALLOW_POWER;
    if (g_lang == LANG_ZH) feat |= SWKBD_PREDICTIVE_INPUT;
    swkbdSetFeatures(&swkbd, feat);
    swkbdSetButton(&swkbd, SWKBD_BUTTON_LEFT, tr().swkbdCancel, false);
    swkbdSetButton(&swkbd, SWKBD_BUTTON_RIGHT, tr().swkbdSearch, true);

    SwkbdButton btn = swkbdInputText(&swkbd, inputBuf, sizeof(inputBuf));
    if (btn == SWKBD_BUTTON_RIGHT) {
        outKw = std::string(inputBuf);
        return true;
    }
    return false;
}

//4
std::unordered_map<std::string, std::string>
loadNameMapFromFile(const char* path) {
    std::unordered_map<std::string, std::string> map;
    FILE* f = fopen(path, "r");
    if (!f) return map;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        std::string s(line);
        size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq);
        std::string v = s.substr(eq + 1);
        while (!v.empty() && (v.back() == '\r' ||
               v.back() == '\n' || v.back() == ' ')) {
            v.pop_back();
        }
        if (k.size() == 16 && !v.empty()) {
            std::transform(k.begin(), k.end(), k.begin(), ::toupper);
            map[k] = v;
        }
    }
    fclose(f);
    return map;
}

std::string formatTitleId(u64 tid) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%016llX", (unsigned long long)tid);
    return std::string(buf);
}

static std::string g_ptmStatus = "";

std::vector<GameEntry> loadRecentGames() {
    std::vector<GameEntry> result;
    auto customNames = loadNameMapFromFile("sdmc:/3ds/titles.txt");
    auto cachedNames = loadNameMapFromFile(NAME_CACHE_PATH);
    std::unordered_map<u64, GameEntry> installedMap;
    std::vector<u64> installedOrder;
    std::unordered_set<u32> updateLowIds;
    std::unordered_set<u32> dlcLowIds;

    u64 selfTid = 0;
    APT_GetProgramID(&selfTid);

    u32 count = 0;
    if (R_SUCCEEDED(AM_GetTitleCount(MEDIATYPE_SD, &count)) &&
        count > 0) {
        std::vector<u64> tids(count);
        u32 readCount = 0;
        if (R_SUCCEEDED(AM_GetTitleList(
                &readCount, MEDIATYPE_SD, count, tids.data()))) {
            for (u32 i = 0; i < readCount; ++i) {
                u64 tid = tids[i];
                u32 highId = (u32)(tid >> 32);
                u32 lowId = (u32)(tid & 0xFFFFFFFFULL);
                if (highId == 0x0004000EULL) {
                    updateLowIds.insert(lowId);
                } else if (highId == 0x0004008CULL) {
                    dlcLowIds.insert(lowId);
                }
            }

            for (u32 i = 0; i < readCount; ++i) {
                u64 tid = tids[i];
                if (tid == selfTid || tid == 0x0004000000F3DB50ULL) {
                    continue;
                }
                if ((tid >> 32) == 0x00040000ULL) {
                    u32 lowId = (u32)(tid & 0xFFFFFFFFULL);
                    std::string tidStr = formatTitleId(tid);
                    GameEntry entry;
                    entry.titleId = tid;
                    entry.recentIndex = 0;
                    entry.installIndex = (int)installedOrder.size();
                    entry.titleIdStr = tidStr;
                    entry.hasCustomName = customNames.count(tidStr) > 0;
                    if (entry.hasCustomName) {
                        entry.name = customNames[tidStr];
                        entry.nameLoaded = true;
                    } else if (cachedNames.count(tidStr) > 0) {
                        entry.name = cachedNames[tidStr];
                        entry.nameLoaded = true;
                    } else {
                        entry.name = tidStr;
                        entry.nameLoaded = false;
                    }
                    entry.iconLoaded = false;
                    entry.hasIcon = false;
                    entry.hasUpdate = (updateLowIds.count(lowId) > 0);
                    entry.hasDlc = (dlcLowIds.count(lowId) > 0);
                    entry.hasLuma = false;
                    entry.lumaChecked = false;

                    installedMap[tid] = entry;
                    installedOrder.push_back(tid);
                }
            }
        }
    }

    std::unordered_map<u64, u32> lastPlayedTime;
    size_t totalScanned = 0;

    u32 extDataPath[3] = { MEDIATYPE_NAND, 0xF000000B, 0 };
    FS_Path archPath = {
        PATH_BINARY, sizeof(extDataPath), extDataPath
    };

    FS_Archive extArchive = 0;
    Result archRes = FSUSER_OpenArchive(
        &extArchive, ARCHIVE_SHARED_EXTDATA, archPath);
    if (R_SUCCEEDED(archRes)) {
        Handle dirHandle = 0;
        if (R_SUCCEEDED(FSUSER_OpenDirectory(
                &dirHandle, extArchive, fsMakePath(PATH_ASCII, "/")))) {
            FS_DirectoryEntry entries[16];
            u32 entriesRead = 0;
            while (R_SUCCEEDED(FSDIR_Read(
                    dirHandle, &entriesRead, 16, entries)) &&
                   entriesRead > 0) {
                for (u32 d = 0; d < entriesRead; ++d) {
                    char fname[64] = "/";
                    int pos = 1;
                    for (int k = 0; k < 60 &&
                         entries[d].name[k] != 0; ++k) {
                        fname[pos++] =
                            (char)(entries[d].name[k] & 0x7F);
                    }
                    fname[pos] = '\0';

                    Handle fh = 0;
                    if (R_SUCCEEDED(FSUSER_OpenFile(
                            &fh, extArchive,
                            fsMakePath(PATH_ASCII, fname),
                            FS_OPEN_READ, 0))) {
                        u64 fSize = 0;
                        FSFILE_GetSize(fh, &fSize);

                        if (fSize >= 24 && fSize <= 2 * 1024 * 1024) {
                            std::vector<u8> buf((size_t)fSize);
                            u32 bRead = 0;
                            if (R_SUCCEEDED(FSFILE_Read(
                                    fh, &bRead, 0,
                                    buf.data(), (u32)fSize))) {
                                totalScanned += bRead / 24;

                                for (size_t off = 0;
                                     off + 24 <= bRead; off += 4) {
                                    u64 tid = 0;
                                    memcpy(&tid, buf.data() + off, 8);

                                    if ((tid >> 32) == 0x00040000ULL &&
                                        installedMap.count(tid)) {
                                        u32 w[4] = { 0 };
                                        memcpy(w, buf.data() + off + 8,
                                               16);

                                        u64 nowMs = osGetTime();
                                        u32 nowSec =
                                            (nowMs > 3155673600000ULL)
                                            ? (u32)((nowMs -
                                              3155673600000ULL) / 1000)
                                            : 1600000000U;
                                        u32 maxTs = nowSec + 86400U;

                                        u32 bestTs = 0;
                                        for (u32 c : w) {
                                            if (c > 315000000U &&
                                                c <= maxTs &&
                                                c > bestTs) {
                                                bestTs = c;
                                            }
                                        }
                                        if (bestTs == 0) {
                                            bestTs = (u32)(off / 4);
                                        }
                                        if (!lastPlayedTime.count(tid) ||
                                            bestTs > lastPlayedTime[tid]) {
                                            lastPlayedTime[tid] = bestTs;
                                        }
                                    }
                                }
                            }
                        }
                        FSFILE_Close(fh);
                    }
                }
            }
            FSDIR_Close(dirHandle);
        }
        FSUSER_CloseArchive(extArchive);

        std::vector<std::pair<u32, u64>> sortedPlayed;
        for (const auto& kv : lastPlayedTime) {
            sortedPlayed.push_back({ kv.second, kv.first });
        }
        std::sort(sortedPlayed.begin(), sortedPlayed.end(),
            [](const std::pair<u32, u64>& a,
               const std::pair<u32, u64>& b) {
                return a.first > b.first;
            });

        std::unordered_set<u64> addedSet;
        for (const auto& item : sortedPlayed) {
            result.push_back(installedMap[item.second]);
            addedSet.insert(item.second);
        }

        g_ptmStatus = "Log:" + std::to_string(sortedPlayed.size()) +
                      "/" + std::to_string(totalScanned);

        for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
            u64 tid = installedOrder[i];
            if (!addedSet.count(tid)) {
                result.push_back(installedMap[tid]);
                addedSet.insert(tid);
            }
        }
    } else {
        char buf[32];
        snprintf(buf, sizeof(buf), "NoExt:%08lX", archRes);
        g_ptmStatus = std::string(buf);
        for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
            result.push_back(installedMap[installedOrder[i]]);
        }
    }

    for (size_t i = 0; i < result.size(); ++i) {
        result[i].recentIndex = (int)i;
    }
    return result;
}

//5
bool dirExists(const char* path) {
    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
}

std::string toUpperAscii(const std::string& s) {
    std::string out = s;
    for (char& ch : out) {
        if (ch >= 'a' && ch <= 'z') {
            ch = (char)(ch - 'a' + 'A');
        }
    }
    return out;
}

bool launchTitle(u64 titleId, std::string& msg) {
    u8 param[0x300];
    u8 hmac[0x20];
    memset(param, 0, sizeof(param));
    memset(hmac, 0, sizeof(hmac));

    Result res = APT_PrepareToDoApplicationJump(
        0, titleId, MEDIATYPE_SD);
    if (R_FAILED(res)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Prep Err: %08lX", res);
        msg = std::string(buf);
        return false;
    }

    res = APT_DoApplicationJump(param, sizeof(param), hmac);
    if (R_FAILED(res)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Jump Err: %08lX", res);
        msg = std::string(buf);
        return false;
    }
    return true;
}

static std::vector<u16> utf8ToFsUtf16(const std::string& utf8Path) {
    std::string rel = (utf8Path.rfind("sdmc:", 0) == 0)
                      ? utf8Path.substr(5) : utf8Path;
    while (rel.size() > 1 && rel.back() == '/') rel.pop_back();
    std::vector<u16> out(rel.size() + 1, 0);
    ssize_t len = utf8_to_utf16(
        out.data(), (const uint8_t*)rel.c_str(), rel.size());
    if (len < 0) len = 0;
    out[len] = 0;
    out.resize((size_t)len + 1);
    return out;
}

Result deleteDirKernelFast(const std::string& dirPath) {
    if (!dirExists(dirPath.c_str())) return 0;

    std::vector<u16> u16Path = utf8ToFsUtf16(dirPath);
    FS_Path fsPath = {
        PATH_UTF16, (u32)(u16Path.size() * sizeof(u16)), u16Path.data()
    };

    FS_Archive sdmcArchive = 0;
    Result res = FSUSER_OpenArchive(
        &sdmcArchive, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""));
    if (R_SUCCEEDED(res)) {
        res = FSUSER_DeleteDirectoryRecursively(sdmcArchive, fsPath);
        FSUSER_CloseArchive(sdmcArchive);
    }
    return res;
}

bool checkLumaTitleDir(const std::string& dirPath) {
    DIR* dir = opendir(dirPath.c_str());
    if (!dir) return false;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        if (toLowerAscii(name) != "locale.txt") {
            closedir(dir);
            return true;
        }
    }
    closedir(dir);
    return false;
}

bool lumaTitleDirHasOtherEntries(const std::string& titleId) {
    std::string up = toUpperAscii(titleId);
    std::string lo = toLowerAscii(titleId);

    if (checkLumaTitleDir("sdmc:/luma/titles/" + up)) return true;
    if (up != lo && checkLumaTitleDir("sdmc:/luma/titles/" + lo))
        return true;
    return false;
}

bool fileExists(const char* path) {
    struct stat st;
    return (stat(path, &st) == 0 && S_ISREG(st.st_mode));
}

bool cleanLumaPatchInDir(const std::string& titleDir) {
    if (!dirExists(titleDir.c_str())) return true;

    std::string romfsDir = titleDir + "/romfs";
    if (dirExists(romfsDir.c_str())) {
        if (R_FAILED(deleteDirKernelFast(romfsDir))) return false;
    }

    std::string codeBin = titleDir + "/code.bin";
    if (fileExists(codeBin.c_str())) unlink(codeBin.c_str());

    std::string codeIps = titleDir + "/code.ips";
    if (fileExists(codeIps.c_str())) unlink(codeIps.c_str());

    rmdir(titleDir.c_str());
    return true;
}

bool cleanLumaTitleDir(u64 titleId) {
    char up[32], lo[32];
    snprintf(up, sizeof(up), "%016llX", (unsigned long long)titleId);
    snprintf(lo, sizeof(lo), "%016llx", (unsigned long long)titleId);

    bool ok1 = cleanLumaPatchInDir(
        std::string("sdmc:/luma/titles/") + up);
    bool ok2 = true;
    if (strcmp(up, lo) != 0) {
        ok2 = cleanLumaPatchInDir(
            std::string("sdmc:/luma/titles/") + lo);
    }
    return ok1 && ok2;
}

bool deleteTitleOptions(u64 titleId, int mode, std::string& msg) {
    if (mode == 2) {
        Result res = AM_DeleteTitle(MEDIATYPE_SD, titleId);
        if (R_FAILED(res)) {
            char buf[64];
            snprintf(buf, sizeof(buf), "Err: %08lX", res);
            msg = std::string(buf);
            return false;
        }
        msg = tr().delTitleKeepTkt;
        return true;
    }

    u64 lowId = titleId & 0x00000000FFFFFFFFULL;
    u64 updateTid = 0x0004000E00000000ULL | lowId;
    u64 dlcTid = 0x0004008C00000000ULL | lowId;

    if (mode == 3) {
        AM_DeleteTitle(MEDIATYPE_SD, updateTid);
        AM_DeleteTicket(updateTid);
        msg = tr().delUpdOk;
        return true;
    }
    if (mode == 4) {
        AM_DeleteTitle(MEDIATYPE_SD, dlcTid);
        AM_DeleteTicket(dlcTid);
        msg = tr().delDlcOk;
        return true;
    }
    if (mode == 5) {
        if (!cleanLumaTitleDir(titleId)) {
            msg = tr().cleanLumaFail;
            return false;
        }
        msg = tr().cleanLumaOk;
        return true;
    }

    Result resTitle = AM_DeleteTitle(MEDIATYPE_SD, titleId);
    Result resTicket = AM_DeleteTicket(titleId);
    if (R_FAILED(resTitle) && R_FAILED(resTicket)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Err: %08lX", resTitle);
        msg = std::string(buf);
        return false;
    }

    if (mode == 0) {
        AM_DeleteTitle(MEDIATYPE_SD, updateTid);
        AM_DeleteTicket(updateTid);
        AM_DeleteTitle(MEDIATYPE_SD, dlcTid);
        AM_DeleteTicket(dlcTid);
        cleanLumaTitleDir(titleId);
        msg = tr().delAllOk;
    } else {
        msg = tr().delGameTktOk;
    }
    return true;
}

//6
void renderUI(std::vector<GameEntry>& games, int cursor,
              SortMode sortMode, const std::string& filterKw,
              bool confirmDelete, const std::string& statusMsg) {
    u16 fbW = 0, fbH = 0;
    u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fbW, &fbH);
    clearScreen(fb, COL_BG);

    const char* sortLabel = tr().sortNames[(int)sortMode];

    char headerBuf[96];
    if (!filterKw.empty()) {
        snprintf(headerBuf, sizeof(headerBuf), tr().foundHdrFmt,
                 games.empty() ? 0 : cursor + 1,
                 (int)games.size(), sortLabel, filterKw.c_str());
    } else {
        snprintf(headerBuf, sizeof(headerBuf), tr().gamesHdrFmt,
                 games.empty() ? 0 : cursor + 1,
                 (int)games.size(), sortLabel, g_ptmStatus.c_str());
    }

    drawMedText(fb, 10, 5, headerBuf, COL_CYAN, 390);
    drawRect(fb, 8, 23, 384, 1, COL_GRAY);

    if (games.empty()) {
        drawMedText(fb, 20, 95,
                    filterKw.empty() ? tr().noSdGames
                                     : tr().noMatchGames,
                    COL_GRAY);
    } else {
        int maxVis = 6;
        int startIdx = (cursor >= maxVis) ? (cursor - maxVis + 1) : 0;
        int endIdx = std::min((int)games.size(), startIdx + maxVis);

        int rowY = 30;
        for (int i = startIdx; i < endIdx; ++i) {
            if (!games[i].iconLoaded) {
                std::string smdhName;
                games[i].hasIcon = loadGameSMDHInfo(
                    games[i].titleId, games[i].smallIcon, smdhName);
                if (!games[i].nameLoaded) {
                    if (!games[i].hasCustomName &&
                        !smdhName.empty()) {
                        games[i].name = smdhName;
                    }
                    games[i].nameLoaded = true;
                    g_nameCacheDirty = true;
                }
                games[i].iconLoaded = true;
            }

            bool isSel = (i == cursor);
            if (isSel) {
                drawRect(fb, 8, rowY - 1, 384, 26,
                         confirmDelete ? COL_WARN_BG : COL_SEL_BG);
                drawMedText(fb, 10, rowY + 6, ">", COL_YELLOW);
            }

            drawSmallIcon(fb, 24, rowY,
                          games[i].smallIcon, games[i].hasIcon);
            const std::string& disp = (sortMode == SORT_TID)
                                      ? games[i].titleIdStr
                                      : games[i].name;
            drawMedText(fb, 54, rowY + 6, disp,
                        isSel ? COL_YELLOW : COL_WHITE, 388);
            rowY += 27;
        }
    }

    drawRect(fb, 8, 195, 384, 1, COL_GRAY);

    if (confirmDelete && !games.empty()) {
        std::string extra;
        std::string medText = tr().delBaseHelp;
        if (games[cursor].hasUpdate) {
            extra += "+U";
            medText += tr().delUpdTag;
        }
        if (games[cursor].hasDlc) {
            extra += " +D";
            medText += " [R]D";
        }
        if (games[cursor].hasLuma) {
            extra += " +Luma";
            medText += " [SEL]Luma";
        }
        medText += tr().delCancelTag;

        int subMaxX = extra.empty() ? 388 : 254;
        drawMedText(fb, 10, 201, "ID:" + games[cursor].titleIdStr,
                    COL_YELLOW, subMaxX);
        if (!extra.empty()) {
            drawMedText(fb, 260, 201, extra, COL_YELLOW, 390);
        }
        drawMedText(fb, 10, 221, medText, COL_RED, 390);
    } else {
        if (!games.empty()) {
            std::string extra;
            if (games[cursor].hasUpdate) extra += "+U";
            if (games[cursor].hasDlc)    extra += " +D";

            std::string subInfo = (sortMode == SORT_TID)
                ? (tr().namePrefix + games[cursor].name)
                : ("ID:" + games[cursor].titleIdStr);

            int subMaxX = extra.empty() ? 388 : 320;
            drawMedText(fb, 10, 201, subInfo, COL_GRAY, subMaxX);
            if (!extra.empty()) {
                drawMedText(fb, 326, 201, extra, COL_YELLOW, 390);
            }
        }
        if (!statusMsg.empty()) {
            drawMedText(fb, 10, 221, statusMsg, COL_GREEN, 390);
        } else if (!filterKw.empty()) {
            drawMedText(fb, 10, 221, tr().filterHelp, COL_WHITE, 390);
        } else {
            drawMedText(fb, 10, 221, tr().mainHelp, COL_WHITE, 390);
        }
    }

    gfxFlushBuffers();
    gfxSwapBuffers();
}

//7
int main(int argc, char** argv) {
    gfxInitDefault();
    gfxSetDoubleBuffering(GFX_TOP, true);

    loadLangConfig();
    g_hasSysFont = R_SUCCEEDED(fontEnsureMapped());

    Result amRes = amInit();
    auto allGames = R_SUCCEEDED(amRes)
                    ? loadRecentGames() : decltype(loadRecentGames())();
    auto games = allGames;
    std::string filterKw = "";
    std::string statusMsg = R_SUCCEEDED(amRes) ? "" : "amInit failed!";

    int cursor = 0;
    SortMode sortMode = SORT_RECENT;
    bool confirmDelete = false;
    char msgBuf[128];

    renderUI(games, cursor, sortMode, filterKw,
             confirmDelete, statusMsg);

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        if (kDown & KEY_START) break;

        if (confirmDelete && !games.empty()) {
            u32 validDelKeys = KEY_X | KEY_Y | KEY_A;
            if (games[cursor].hasUpdate) validDelKeys |= KEY_L;
            if (games[cursor].hasDlc)    validDelKeys |= KEY_R;
            if (games[cursor].hasLuma)   validDelKeys |= KEY_SELECT;

            if (kDown & validDelKeys) {
                int delMode = 0;
                if (kDown & KEY_Y) delMode = 1;
                else if (kDown & KEY_A) delMode = 2;
                else if (kDown & KEY_L) delMode = 3;
                else if (kDown & KEY_R) delMode = 4;
                else if (kDown & KEY_SELECT) delMode = 5;

                confirmDelete = false;
                statusMsg = tr().deletingMsg;
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
                gspWaitForVBlank();

                u64 targetTid = games[cursor].titleId;
                if (deleteTitleOptions(targetTid, delMode, statusMsg)) {
                    if (delMode <= 2) {
                        games.erase(games.begin() + cursor);
                        allGames.erase(
                            std::remove_if(allGames.begin(),
                                allGames.end(),
                                [targetTid](const GameEntry& g) {
                                    return g.titleId == targetTid;
                                }),
                            allGames.end());
                        saveNameCache(allGames);
                        if (cursor >= (int)games.size() && cursor > 0)
                            cursor--;
                    } else if (delMode == 3) {
                        games[cursor].hasUpdate = false;
                        for (auto& g : allGames)
                            if (g.titleId == targetTid)
                                g.hasUpdate = false;
                    } else if (delMode == 4) {
                        games[cursor].hasDlc = false;
                        for (auto& g : allGames)
                            if (g.titleId == targetTid)
                                g.hasDlc = false;
                    } else if (delMode == 5) {
                        games[cursor].hasLuma = false;
                        for (auto& g : allGames)
                            if (g.titleId == targetTid)
                                g.hasLuma = false;
                    }
                }
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            } else if (kDown & KEY_B) {
                confirmDelete = false;
                statusMsg = tr().canceledMsg;
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            }
        } else {

//8
            if ((kDown & KEY_UP) && !games.empty()) {
                cursor = (cursor - 1 + (int)games.size())
                         % (int)games.size();
                statusMsg.clear();
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            } else if ((kDown & KEY_DOWN) && !games.empty()) {
                cursor = (cursor + 1) % (int)games.size();
                statusMsg.clear();
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            } else if ((kDown & KEY_LEFT) && !games.empty()) {
                cursor = std::max(0, cursor - 6);
                statusMsg.clear();
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            } else if ((kDown & KEY_RIGHT) && !games.empty()) {
                cursor = std::min((int)games.size() - 1, cursor + 6);
                statusMsg.clear();
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            } else if (kDown & KEY_SELECT) {
                g_lang = (g_lang == LANG_ZH) ? LANG_EN : LANG_ZH;
                saveLangConfig();
                statusMsg = tr().langSwitched;
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            } else if ((kDown & KEY_L) && !allGames.empty()) {
                SortMode nextMode =
                    (SortMode)(((int)sortMode + 1) % 4);
                if (nextMode == SORT_NAME &&
                    hasAnyUnloadedName(allGames)) {
                    statusMsg = tr().cachingMsg;
                    renderUI(games, cursor, sortMode, filterKw,
                             confirmDelete, statusMsg);
                    gspWaitForVBlank();
                }
                sortMode = nextMode;
                sortGameList(allGames, sortMode);
                games = buildFilteredGames(allGames, filterKw);
                cursor = 0;
                statusMsg = tr().sortMsgs[(int)sortMode];
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            } else if ((kDown & KEY_R) && !allGames.empty()) {
                std::string kw;
                if (promptSearchKeyword(kw)) {
                    if (!kw.empty()) {
                        if (hasAnyUnloadedName(allGames)) {
                            statusMsg = tr().cachingMsg;
                            renderUI(games, cursor, sortMode,
                                     filterKw, confirmDelete,
                                     statusMsg);
                            gspWaitForVBlank();
                        }
                        ensureAllSMDHLoaded(allGames);
                    }
                    filterKw = kw;
                    games = buildFilteredGames(allGames, filterKw);
                    cursor = 0;
                    if (filterKw.empty()) {
                        statusMsg = tr().filterCleared;
                    } else if (games.empty()) {
                        snprintf(msgBuf, sizeof(msgBuf),
                                 tr().noMatchFmt, filterKw.c_str());
                        statusMsg = msgBuf;
                    } else {
                        snprintf(msgBuf, sizeof(msgBuf),
                                 tr().matchedFmt, (int)games.size());
                        statusMsg = msgBuf;
                    }
                } else {
                    statusMsg = tr().searchCancel;
                }
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            } else if ((kDown & KEY_B) && !filterKw.empty()) {
                filterKw.clear();
                games = allGames;
                cursor = 0;
                statusMsg = tr().filterCleared;
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            } else if ((kDown & KEY_A) && !games.empty()) {
                if (g_nameCacheDirty) saveNameCache(allGames);
                statusMsg = tr().launchingMsg;
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
                gspWaitForVBlank();
                if (R_SUCCEEDED(amRes)) { amExit(); amRes = -1; }
                if (launchTitle(games[cursor].titleId, statusMsg)) {
                    while (aptMainLoop()) gspWaitForVBlank();
                    break;
                } else {
                    amRes = amInit();
                    renderUI(games, cursor, sortMode, filterKw,
                             confirmDelete, statusMsg);
                }
            } else if ((kDown & KEY_X) && !games.empty()) {
                if (!games[cursor].lumaChecked) {
                    bool hasL = lumaTitleDirHasOtherEntries(
                        games[cursor].titleIdStr);
                    games[cursor].hasLuma = hasL;
                    games[cursor].lumaChecked = true;
                    u64 targetTid = games[cursor].titleId;
                    for (auto& g : allGames) {
                        if (g.titleId == targetTid) {
                            g.hasLuma = hasL;
                            g.lumaChecked = true;
                        }
                    }
                }
                confirmDelete = true;
                statusMsg.clear();
                renderUI(games, cursor, sortMode, filterKw,
                         confirmDelete, statusMsg);
            }
        }
        gspWaitForVBlank();
    }

    if (g_nameCacheDirty) saveNameCache(allGames);
    if (R_SUCCEEDED(amRes)) amExit();
    gfxExit();
    return 0;
}
