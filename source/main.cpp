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

static const Color COL_BG = { 18,  22,  30 };
static const Color COL_WHITE = { 240, 240, 240 };
static const Color COL_CYAN = { 80, 220, 255 };
static const Color COL_GREEN = { 80, 240, 120 };
static const Color COL_YELLOW = { 255, 220,  60 };
static const Color COL_GRAY = { 140, 150, 165 };
static const Color COL_RED = { 255,  90,  90 };
static const Color COL_SEL_BG = { 40,  55,  80 };
static const Color COL_WARN_BG = { 90,  25,  25 };

enum SortMode {
    SORT_RECENT = 0,
    SORT_NAME = 1,
    SORT_TID = 2,
    SORT_INSTALL = 3
};

static bool g_hasSysFont = false;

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

inline void blendPixel(u8* fb, int px, int py, Color c, u8 alpha) {
    if (!fb || alpha == 0 || px < 0 || px >= SCREEN_W || py < 0 || py >= SCREEN_H) return;
    int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
    if (alpha == 255) {
        fb[idx + 0] = c.b;
        fb[idx + 1] = c.g;
        fb[idx + 2] = c.r;
    }
    else {
        u32 a = alpha;
        u32 inv = 255 - a;
        fb[idx + 0] = (u8)((c.b * a + fb[idx + 0] * inv) / 255);
        fb[idx + 1] = (u8)((c.g * a + fb[idx + 1] * inv) / 255);
        fb[idx + 2] = (u8)((c.r * a + fb[idx + 2] * inv) / 255);
    }
}
//2
void drawSysGlyph(u8* fb, int dstX, int dstY, const fontGlyphPos_s& gpos, Color c, float scale) {
    const u8* sheet = (const u8*)fontGetGlyphSheetTex(NULL, gpos.sheetIndex);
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

    int drawW = std::max(1, (int)(gw * scale + 0.5f));
    int drawH = std::max(1, (int)(gh * scale + 0.5f));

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
        int ty = sy / 8;
        int py = sy % 8;

        for (int dx = 0; dx < drawW; ++dx) {
            int sx = srcX0 + (dx * gw) / drawW;
            if (sx < 0 || sx >= sheetW) continue;
            int tx = sx / 8;
            int px = sx % 8;

            int tileIdx = ty * tilesPerRow + tx;
            int inTile = tileOrder[py * 8 + px];

            u8 byteVal = sheet[tileIdx * 32 + (inTile >> 1)];
            u8 a4 = (inTile & 1) ? (byteVal >> 4) : (byteVal & 0x0F);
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
        int h = dy1 - dy0;
        for (int col = 0; col < 8; ++col) {
            if (bits & (1 << (7 - col))) {
                int dx0 = (col * 3) / 2;
                int dx1 = ((col + 1) * 3) / 2;
                drawRect(fb, x + dx0, y + dy0, dx1 - dx0, h, c);
            }
        }
    }
}

void drawMedText(u8* fb, int x, int y, const std::string& text, Color c, int maxX = SCREEN_W - 10) {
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
    int baselineOffset = (int)(tglp->baselinePos * scale);

    const uint8_t* p = (const uint8_t*)text.c_str();
    float curX = (float)x;

    while (*p) {
        uint32_t codepoint = 0;
        ssize_t units = decode_utf8(&codepoint, p);
        if (units <= 0) {
            p++;
            continue;
        }
        p += units;

        if (codepoint == '\r' || codepoint == '\n') continue;

        int glyphIdx = fontGlyphIndexFromCodePoint(NULL, codepoint);
        fontGlyphPos_s gpos;
        fontCalcGlyphPos(&gpos, NULL, glyphIdx, GLYPH_POS_CALC_VTXCOORD, scale, scale);

        float adv = gpos.xAdvance;
        if (adv <= 0.1f) adv = 12.0f * scale;
        if (curX + adv > maxX) break;

        int drawX = (int)(curX + gpos.vtxcoord.left + 0.5f);
        int drawY = y + baselineOffset + (int)(gpos.vtxcoord.top + 0.5f) - 17;
        drawSysGlyph(fb, drawX, drawY, gpos, c, scale);

        curX += adv;
    }
}

void drawSmallIcon(u8* fb, int dstX, int dstY, const u16* iconData, bool hasIcon) {
    const int iconSize = 24;
    if (!hasIcon || !iconData) {
        drawRect(fb, dstX, dstY, iconSize, iconSize, { 55, 65, 85 });
        drawRect(fb, dstX + 2, dstY + 2, iconSize - 4, iconSize - 4, { 35, 42, 56 });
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

    for (int sy = 0; sy < iconSize; ++sy) {
        int py = dstY + sy;
        if (py < 0 || py >= SCREEN_H) continue;
        int ty = sy / 8;
        int inY = sy % 8;

        for (int sx = 0; sx < iconSize; ++sx) {
            int px = dstX + sx;
            if (px < 0 || px >= SCREEN_W) continue;
            int tx = sx / 8;
            int inX = sx % 8;

            int tileIdx = ty * 3 + tx;
            int inTile = tileOrder[inY * 8 + inX];
            u16 rgb565 = iconData[tileIdx * 64 + inTile];

            u8 r = (u8)(((rgb565 >> 11) & 0x1F) * 255 / 31);
            u8 g = (u8)(((rgb565 >> 5) & 0x3F) * 255 / 63);
            u8 b = (u8)((rgb565 & 0x1F) * 255 / 31);

            int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
            fb[idx + 0] = b;
            fb[idx + 1] = g;
            fb[idx + 2] = r;
        }
    }
}

//3
std::string decodeUtf16LeToUtf8(const u8* rawBytes, size_t maxChars) {
    std::string out;
    out.reserve(maxChars * 3);

    for (size_t i = 0; i < maxChars; ++i) {
        u16 ch = (u16)(rawBytes[i * 2] | (rawBytes[i * 2 + 1] << 8));
        if (ch == 0x0000) break;

        if (ch == '\n' || ch == '\r' || ch == '\t') {
            out.push_back(' ');
            continue;
        }

        u32 cp = ch;
        if (ch >= 0xD800 && ch <= 0xDBFF && (i + 1) < maxChars) {
            u16 low = (u16)(rawBytes[(i + 1) * 2] | (rawBytes[(i + 1) * 2 + 1] << 8));
            if (low >= 0xDC00 && low <= 0xDFFF) {
                cp = 0x10000 + (((u32)(ch - 0xD800) << 10) | (u32)(low - 0xDC00));
                i++;
            }
            else {
                continue;
            }
        }
        else if (ch >= 0xDC00 && ch <= 0xDFFF) {
            continue;
        }

        if (cp < 0x80) {
            out.push_back((char)cp);
        }
        else if (cp < 0x800) {
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
        else if (cp < 0x10000) {
            out.push_back((char)(0xE0 | (cp >> 12)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
        else {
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
        if (g.nameLoaded && !g.hasCustomName && !g.name.empty() && g.name != g.titleIdStr) {
            fprintf(f, "%s=%s\n", g.titleIdStr.c_str(), g.name.c_str());
        }
    }
    fclose(f);
    g_nameCacheDirty = false;
}

bool loadGameSMDHInfo(u64 titleId, u16* outIcon, std::string& outName) {
    u32 archParams[4] = {
        (u32)(titleId & 0xFFFFFFFF),
        (u32)(titleId >> 32),
        MEDIATYPE_SD,
        0
    };
    u32 iconLowPath[5] = { 0, 0, 2, 0x6E6F6369, 0 };
    FS_Path aPath = { PATH_BINARY, sizeof(archParams), archParams };
    FS_Path fPath = { PATH_BINARY, sizeof(iconLowPath), iconLowPath };

    Handle fh = 0;
    Result res = FSUSER_OpenFileDirectly(&fh, ARCHIVE_SAVEDATA_AND_CONTENT, aPath, fPath, FS_OPEN_READ, 0);
    if (R_FAILED(res)) return false;

    static u8 smdhBuf[0x36C0];
    u32 bytesRead = 0;
    res = FSFILE_Read(fh, &bytesRead, 0, smdhBuf, 0x36C0);
    FSFILE_Close(fh);

    if (R_FAILED(res) || bytesRead != 0x36C0 || memcmp(smdhBuf, "SMDH", 4) != 0) {
        return false;
    }

    memcpy(outIcon, smdhBuf + 0x2040, 0x480);

    static const int langPriority[] = { 6, 11, 1, 0, 2, 3, 4, 5, 7, 8, 9, 10, 12, 13, 14, 15 };

    for (int lang : langPriority) {
        const u8* titleSlot = smdhBuf + 0x08 + lang * 0x200;
        std::string title = decodeUtf16LeToUtf8(titleSlot, 0x40);
        if (!title.empty()) {
            outName = title;
            break;
        }
    }

    if (outName.empty()) {
        for (int lang : langPriority) {
            const u8* longTitleSlot = smdhBuf + 0x08 + lang * 0x200 + 0x80;
            std::string title = decodeUtf16LeToUtf8(longTitleSlot, 0x80);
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
            g.hasIcon = loadGameSMDHInfo(g.titleId, g.smallIcon, smdhName);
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
        std::sort(games.begin(), games.end(), [](const GameEntry& a, const GameEntry& b) {
            return a.recentIndex < b.recentIndex;
            });
    }
    else if (mode == SORT_NAME) {
        ensureAllSMDHLoaded(games);
        std::sort(games.begin(), games.end(), [](const GameEntry& a, const GameEntry& b) {
            std::string la = toLowerAscii(a.name);
            std::string lb = toLowerAscii(b.name);
            if (la != lb) return la < lb;
            return a.titleId < b.titleId;
            });
    }
    else if (mode == SORT_TID) {
        std::sort(games.begin(), games.end(), [](const GameEntry& a, const GameEntry& b) {
            return a.titleId < b.titleId;
            });
    }
    else if (mode == SORT_INSTALL) {
        std::sort(games.begin(), games.end(), [](const GameEntry& a, const GameEntry& b) {
            return a.installIndex < b.installIndex;
            });
    }
}

std::vector<GameEntry> buildFilteredGames(const std::vector<GameEntry>& allGames, const std::string& filterKw) {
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

    swkbdInit(&swkbd, SWKBD_TYPE_QWERTY, 2, 64);
    swkbdSetHintText(&swkbd, "Keyword (or leave empty for ALL games)");
    swkbdSetInitialText(&swkbd, outKw.c_str());
    swkbdSetFeatures(&swkbd, SWKBD_ALLOW_HOME | SWKBD_ALLOW_RESET | SWKBD_ALLOW_POWER);
    swkbdSetButton(&swkbd, SWKBD_BUTTON_LEFT, "Cancel", false);
    swkbdSetButton(&swkbd, SWKBD_BUTTON_RIGHT, "Search", true);

    SwkbdButton btn = swkbdInputText(&swkbd, inputBuf, sizeof(inputBuf));
    if (btn == SWKBD_BUTTON_RIGHT) {
        outKw = std::string(inputBuf);
        return true;
    }
    return false;
}

//4
std::unordered_map<std::string, std::string> loadNameMapFromFile(const char* path) {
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
        while (!v.empty() && (v.back() == '\r' || v.back() == '\n' || v.back() == ' ')) v.pop_back();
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
    if (R_SUCCEEDED(AM_GetTitleCount(MEDIATYPE_SD, &count)) && count > 0) {
        std::vector<u64> tids(count);
        u32 readCount = 0;
        if (R_SUCCEEDED(AM_GetTitleList(&readCount, MEDIATYPE_SD, count, tids.data()))) {
            // 第一遍：收集更新补丁和 DLC 的 lowId
            for (u32 i = 0; i < readCount; ++i) {
                u64 tid = tids[i];
                u32 highId = (u32)(tid >> 32);
                u32 lowId = (u32)(tid & 0xFFFFFFFFULL);
                if (highId == 0x0004000EULL) {
                    updateLowIds.insert(lowId);
                }
                else if (highId == 0x0004008CULL) {
                    dlcLowIds.insert(lowId);
                }
            }

            // 第二遍：构建游戏主体列表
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
                    }
                    else if (cachedNames.count(tidStr) > 0) {
                        entry.name = cachedNames[tidStr];
                        entry.nameLoaded = true;
                    }
                    else {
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
    FS_Path archPath = { PATH_BINARY, sizeof(extDataPath), extDataPath };

    FS_Archive extArchive = 0;
    Result archRes = FSUSER_OpenArchive(&extArchive, ARCHIVE_SHARED_EXTDATA, archPath);
    if (R_SUCCEEDED(archRes)) {
        Handle dirHandle = 0;
        if (R_SUCCEEDED(FSUSER_OpenDirectory(&dirHandle, extArchive, fsMakePath(PATH_ASCII, "/")))) {
            FS_DirectoryEntry entries[16];
            u32 entriesRead = 0;
            while (R_SUCCEEDED(FSDIR_Read(dirHandle, &entriesRead, 16, entries)) && entriesRead > 0) {
                for (u32 d = 0; d < entriesRead; ++d) {
                    char fname[64] = "/";
                    int pos = 1;
                    for (int k = 0; k < 60 && entries[d].name[k] != 0; ++k) {
                        fname[pos++] = (char)(entries[d].name[k] & 0x7F);
                    }
                    fname[pos] = '\0';

                    Handle fileHandle = 0;
                    if (R_SUCCEEDED(FSUSER_OpenFile(&fileHandle, extArchive, fsMakePath(PATH_ASCII, fname), FS_OPEN_READ, 0))) {
                        u64 fileSize = 0;
                        FSFILE_GetSize(fileHandle, &fileSize);

                        if (fileSize >= 24 && fileSize <= 2 * 1024 * 1024) {
                            std::vector<u8> buf((size_t)fileSize);
                            u32 bytesRead = 0;
                            if (R_SUCCEEDED(FSFILE_Read(fileHandle, &bytesRead, 0, buf.data(), (u32)fileSize))) {
                                totalScanned += bytesRead / 24;

                                for (size_t offset = 0; offset + 24 <= bytesRead; offset += 4) {
                                    u64 tid = 0;
                                    memcpy(&tid, buf.data() + offset, sizeof(u64));

                                    if ((tid >> 32) == 0x00040000ULL && installedMap.count(tid)) {
                                        u32 w1 = 0, w2 = 0, w3 = 0, w4 = 0;
                                        memcpy(&w1, buf.data() + offset + 8, sizeof(u32));
                                        memcpy(&w2, buf.data() + offset + 12, sizeof(u32));
                                        memcpy(&w3, buf.data() + offset + 16, sizeof(u32));
                                        memcpy(&w4, buf.data() + offset + 20, sizeof(u32));

                                        u64 nowMs = osGetTime();
                                        u32 now3dsSec = (nowMs > 3155673600000ULL)
                                            ? (u32)((nowMs - 3155673600000ULL) / 1000ULL)
                                            : 1600000000U;
                                        u32 maxValidTs = now3dsSec + 86400U;

                                        u32 bestTs = 0;
                                        u32 candidates[4] = { w1, w2, w3, w4 };
                                        for (u32 c : candidates) {
                                            if (c > 315000000U && c <= maxValidTs && c > bestTs) {
                                                bestTs = c;
                                            }
                                        }

                                        if (bestTs == 0) {
                                            bestTs = (u32)(offset / 4);
                                        }

                                        if (!lastPlayedTime.count(tid) || bestTs > lastPlayedTime[tid]) {
                                            lastPlayedTime[tid] = bestTs;
                                        }
                                    }
                                }
                            }
                        }
                        FSFILE_Close(fileHandle);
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
            [](const std::pair<u32, u64>& a, const std::pair<u32, u64>& b) {
                return a.first > b.first;
            });

        std::unordered_set<u64> addedSet;
        for (const auto& item : sortedPlayed) {
            result.push_back(installedMap[item.second]);
            addedSet.insert(item.second);
        }

        g_ptmStatus = "Log:" + std::to_string(sortedPlayed.size()) + "/" + std::to_string(totalScanned);

        for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
            u64 tid = installedOrder[i];
            if (!addedSet.count(tid)) {
                result.push_back(installedMap[tid]);
                addedSet.insert(tid);
            }
        }
    }
    else {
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

void ensureDirRecursive(const std::string& path) {
    if (path.empty()) return;
    std::string cur;
    for (size_t i = 0; i < path.size(); ++i) {
        cur.push_back(path[i]);
        if (path[i] == '/' && cur.size() > 6 && !dirExists(cur.c_str())) {
            mkdir(cur.c_str(), 0777);
        }
    }
    if (!dirExists(path.c_str())) {
        mkdir(path.c_str(), 0777);
    }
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

    Result res = APT_PrepareToDoApplicationJump(0, titleId, MEDIATYPE_SD);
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
    std::string rel = (utf8Path.rfind("sdmc:", 0) == 0) ? utf8Path.substr(5) : utf8Path;
    while (rel.size() > 1 && rel.back() == '/') {
        rel.pop_back();
    }
    std::vector<u16> out(rel.size() + 1, 0);
    ssize_t len = utf8_to_utf16(out.data(), (const uint8_t*)rel.c_str(), rel.size());
    if (len < 0) len = 0;
    out[len] = 0;
    out.resize((size_t)len + 1);
    return out;
}

Result deleteDirKernelFast(const std::string& dirPath) {
    if (!dirExists(dirPath.c_str())) return 0;

    std::vector<u16> u16Path = utf8ToFsUtf16(dirPath);
    FS_Path fsPath = { PATH_UTF16, (u32)(u16Path.size() * sizeof(u16)), u16Path.data() };

    FS_Archive sdmcArchive = 0;
    Result res = FSUSER_OpenArchive(&sdmcArchive, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""));
    if (R_SUCCEEDED(res)) {
        res = FSUSER_DeleteDirectoryRecursively(sdmcArchive, fsPath);
        FSUSER_CloseArchive(sdmcArchive);
    }
    return res;
}

bool readLocaleFromDir(const std::string& dirPath, std::string& outFileName, std::vector<u8>& outData) {
    DIR* dir = opendir(dirPath.c_str());
    if (!dir) return false;

    bool found = false;
    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string name = ent->d_name;
        if (toLowerAscii(name) == "locale.txt") {
            outFileName = name;
            std::string localeFullPath = dirPath + "/" + name;
            FILE* f = fopen(localeFullPath.c_str(), "rb");
            if (f) {
                fseek(f, 0, SEEK_END);
                long sz = ftell(f);
                fseek(f, 0, SEEK_SET);
                if (sz >= 0 && sz <= 64 * 1024) {
                    outData.resize((size_t)sz);
                    if (sz > 0) fread(outData.data(), 1, (size_t)sz, f);
                    found = true;
                }
                fclose(f);
            }
            break;
        }
    }
    closedir(dir);
    return found;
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
    std::string upperTid = toUpperAscii(titleId);
    std::string lowerTid = toLowerAscii(titleId);

    if (checkLumaTitleDir("sdmc:/luma/titles/" + upperTid)) return true;
    if (upperTid != lowerTid) {
        if (checkLumaTitleDir("sdmc:/luma/titles/" + lowerTid)) return true;
    }
    return false;
}

bool cleanLumaTitleDir(u64 titleId) {
    char upperTid[32];
    char lowerTid[32];
    snprintf(upperTid, sizeof(upperTid), "%016llX", (unsigned long long)titleId);
    snprintf(lowerTid, sizeof(lowerTid), "%016llx", (unsigned long long)titleId);

    std::string upperDir = std::string("sdmc:/luma/titles/") + upperTid;
    std::string lowerDir = std::string("sdmc:/luma/titles/") + lowerTid;

    bool hasLocale = false;
    std::string actualLocaleName = "locale.txt";
    std::vector<u8> localeData;

    if (dirExists(upperDir.c_str())) {
        hasLocale = readLocaleFromDir(upperDir, actualLocaleName, localeData);
    }
    if (!hasLocale && upperDir != lowerDir && dirExists(lowerDir.c_str())) {
        hasLocale = readLocaleFromDir(lowerDir, actualLocaleName, localeData);
    }

    bool ok1 = true;
    bool ok2 = true;
    if (dirExists(upperDir.c_str())) {
        ok1 = R_SUCCEEDED(deleteDirKernelFast(upperDir));
    }
    if (upperDir != lowerDir && dirExists(lowerDir.c_str())) {
        ok2 = R_SUCCEEDED(deleteDirKernelFast(lowerDir));
    }

    if (!ok1 || !ok2) {
        return false;
    }

    if (hasLocale) {
        ensureDirRecursive(upperDir);
        FILE* f = fopen((upperDir + "/" + actualLocaleName).c_str(), "wb");
        if (f) {
            if (!localeData.empty()) {
                fwrite(localeData.data(), 1, localeData.size(), f);
            }
            fclose(f);
        }
    }

    return true;
}

bool deleteTitleOptions(u64 titleId, int mode, std::string& msg) {
    // 0: All; 1: Title & Ticket; 2: Title; 3: Updates; 4: DLC; 5: Luma
    if (mode == 2) {
        Result resTitle = AM_DeleteTitle(MEDIATYPE_SD, titleId);
        if (R_FAILED(resTitle)) {
            char buf[64];
            snprintf(buf, sizeof(buf), "Err: %08lX", resTitle);
            msg = std::string(buf);
            return false;
        }
        msg = "Deleted Title (Ticket Kept)!";
        return true;
    }

    u64 lowId = titleId & 0x00000000FFFFFFFFULL;
    u64 updateTid = 0x0004000E00000000ULL | lowId;
    u64 dlcTid = 0x0004008C00000000ULL | lowId;

    if (mode == 3) {
        AM_DeleteTitle(MEDIATYPE_SD, updateTid);
        AM_DeleteTicket(updateTid);
        msg = "Deleted Updates!";
        return true;
    }
    if (mode == 4) {
        AM_DeleteTitle(MEDIATYPE_SD, dlcTid);
        AM_DeleteTicket(dlcTid);
        msg = "Deleted DLC!";
        return true;
    }
    if (mode == 5) {
        if (!cleanLumaTitleDir(titleId)) {
            msg = "Failed to clean Luma!";
            return false;
        }
        msg = "Cleaned Luma!";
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

        msg = "Deleted Game, Upd, DLC & Luma!";
    }
    else {
        msg = "Deleted Game & Ticket!";
    }
    return true;
}
//6
void renderUI(std::vector<GameEntry>& games, int cursor, SortMode sortMode, const std::string& filterKw, bool confirmDelete, const std::string& statusMsg) {
    u16 fbW = 0, fbH = 0;
    u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fbW, &fbH);
    clearScreen(fb, COL_BG);

    const char* sortLabel = "Recent";
    if (sortMode == SORT_NAME) sortLabel = "Name";
    else if (sortMode == SORT_TID) sortLabel = "ID";
    else if (sortMode == SORT_INSTALL) sortLabel = "Install";

    char headerBuf[96];
    if (!filterKw.empty()) {
        snprintf(headerBuf, sizeof(headerBuf), "Found (%d/%d) [%s] \"%s\"",
            games.empty() ? 0 : cursor + 1, (int)games.size(), sortLabel, filterKw.c_str());
    }
    else {
        snprintf(headerBuf, sizeof(headerBuf), "Games (%d/%d) [%s] %s",
            games.empty() ? 0 : cursor + 1, (int)games.size(), sortLabel, g_ptmStatus.c_str());
    }

    drawMedText(fb, 10, 5, headerBuf, COL_CYAN, 390);
    drawRect(fb, 8, 23, 384, 1, COL_GRAY);

    if (games.empty()) {
        drawMedText(fb, 20, 95, filterKw.empty() ? "No SD Games Found." : "No Matching Games.", COL_GRAY);
    }
    else {
        int maxVisible = 6;
        int startIdx = 0;
        if (cursor >= maxVisible) startIdx = cursor - maxVisible + 1;
        int endIdx = std::min((int)games.size(), startIdx + maxVisible);

        int rowY = 30;
        for (int i = startIdx; i < endIdx; ++i) {
            if (!games[i].iconLoaded) {
                std::string smdhName;
                games[i].hasIcon = loadGameSMDHInfo(games[i].titleId, games[i].smallIcon, smdhName);
                if (!games[i].nameLoaded) {
                    if (!games[i].hasCustomName && !smdhName.empty()) {
                        games[i].name = smdhName;
                    }
                    games[i].nameLoaded = true;
                    g_nameCacheDirty = true;
                }
                games[i].iconLoaded = true;
            }

            bool isSelected = (i == cursor);
            if (isSelected) {
                drawRect(fb, 8, rowY - 1, 384, 26, confirmDelete ? COL_WARN_BG : COL_SEL_BG);
                drawMedText(fb, 10, rowY + 6, ">", COL_YELLOW);
            }

            drawSmallIcon(fb, 24, rowY, games[i].smallIcon, games[i].hasIcon);
            const std::string& displayStr = (sortMode == SORT_TID) ? games[i].titleIdStr : games[i].name;
            drawMedText(fb, 54, rowY + 6, displayStr, isSelected ? COL_YELLOW : COL_WHITE, 388);

            rowY += 27;
        }
    }

    drawRect(fb, 8, 195, 384, 1, COL_GRAY);

    if (confirmDelete && !games.empty()) {
        std::string extra;
        std::string medText = "[X]All [Y]TitleTicket [A]Title";
        if (games[cursor].hasUpdate) {
            extra += "+U";
            medText += " [L]U";
        }
        if (games[cursor].hasDlc) {
            extra += " +D";
            medText += " [R]D";
        }
        if (games[cursor].hasLuma) {
            extra += " +Luma";
            medText += " [S]Luma";
        }
        medText += " [B]Cancel";

        int subMaxX = extra.empty() ? 388 : 254;
        drawMedText(fb, 10, 201, "ID:" + games[cursor].titleIdStr, COL_YELLOW, subMaxX);
        if (!extra.empty()) {
            drawMedText(fb, 260, 201, extra, COL_YELLOW, 390);
        }
        drawMedText(fb, 10, 221, medText, COL_RED, 390);
    }
    else {
        if (!games.empty()) {
            std::string extra;
            if (games[cursor].hasUpdate) extra += "+U";
            if (games[cursor].hasDlc)    extra += " +D";

            std::string subInfo = (sortMode == SORT_TID)
                ? ("Name:" + games[cursor].name)
                : ("ID:" + games[cursor].titleIdStr);

            int subMaxX = extra.empty() ? 388 : 320;
            drawMedText(fb, 10, 201, subInfo, COL_GRAY, subMaxX);
            if (!extra.empty()) {
                drawMedText(fb, 326, 201, extra, COL_YELLOW, 390);
            }
        }
        if (!statusMsg.empty()) {
            drawMedText(fb, 10, 221, statusMsg, COL_GREEN, 390);
        }
        else if (!filterKw.empty()) {
            drawMedText(fb, 10, 221, "[A]Run [X]Del [L]Sort [R]Find [B]Clear", COL_WHITE, 390);
        }
        else {
            drawMedText(fb, 10, 221, "[A]Run [X]Del [L]Sort [R]Find [</>]Pg", COL_WHITE, 390);
        }
    }

    gfxFlushBuffers();
    gfxSwapBuffers();
}

int main(int argc, char** argv) {
    gfxInitDefault();
    gfxSetDoubleBuffering(GFX_TOP, true);

    g_hasSysFont = R_SUCCEEDED(fontEnsureMapped());

    Result amRes = amInit();
    auto allGames = R_SUCCEEDED(amRes) ? loadRecentGames() : decltype(loadRecentGames())();
    auto games = allGames;
    std::string filterKw = "";
    std::string statusMsg = R_SUCCEEDED(amRes) ? "" : "amInit failed!";

    int cursor = 0;
    SortMode sortMode = SORT_RECENT;
    bool confirmDelete = false;
    renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);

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
                statusMsg = "Deleting, please wait...";
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
                gspWaitForVBlank();

                u64 targetTid = games[cursor].titleId;
                if (deleteTitleOptions(targetTid, delMode, statusMsg)) {
                    if (delMode == 0 || delMode == 1 || delMode == 2) {
                        games.erase(games.begin() + cursor);
                        allGames.erase(
                            std::remove_if(allGames.begin(), allGames.end(),
                                [targetTid](const GameEntry& g) { return g.titleId == targetTid; }),
                            allGames.end()
                        );
                        saveNameCache(allGames);
                        if (cursor >= (int)games.size() && cursor > 0) cursor--;
                    }
                    else if (delMode == 3) {
                        games[cursor].hasUpdate = false;
                        for (auto& g : allGames) if (g.titleId == targetTid) g.hasUpdate = false;
                    }
                    else if (delMode == 4) {
                        games[cursor].hasDlc = false;
                        for (auto& g : allGames) if (g.titleId == targetTid) g.hasDlc = false;
                    }
                    else if (delMode == 5) {
                        games[cursor].hasLuma = false;
                        for (auto& g : allGames) if (g.titleId == targetTid) g.hasLuma = false;
                    }
                }
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
            else if (kDown & KEY_B) {
                confirmDelete = false;
                statusMsg = "Canceled.";
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
        }
        else {
            if ((kDown & KEY_UP) && !games.empty()) {
                cursor = (cursor - 1 + (int)games.size()) % (int)games.size();
                statusMsg.clear();
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
            else if ((kDown & KEY_DOWN) && !games.empty()) {
                cursor = (cursor + 1) % (int)games.size();
                statusMsg.clear();
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
            else if ((kDown & KEY_LEFT) && !games.empty()) {
                cursor = std::max(0, cursor - 6);
                statusMsg.clear();
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
            else if ((kDown & KEY_RIGHT) && !games.empty()) {
                cursor = std::min((int)games.size() - 1, cursor + 6);
                statusMsg.clear();
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
            else if ((kDown & KEY_L) && !allGames.empty()) {
                SortMode nextMode = (SortMode)(((int)sortMode + 1) % 4);
                if (nextMode == SORT_NAME && hasAnyUnloadedName(allGames)) {
                    statusMsg = "Caching names, please wait...";
                    renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
                    gspWaitForVBlank();
                }
                sortMode = nextMode;
                sortGameList(allGames, sortMode);
                games = buildFilteredGames(allGames, filterKw);
                cursor = 0;
                if (sortMode == SORT_RECENT) statusMsg = "Sorted by Recent Play.";
                else if (sortMode == SORT_NAME) statusMsg = "Sorted by Name.";
                else if (sortMode == SORT_TID) statusMsg = "Sorted by Title ID.";
                else statusMsg = "Sorted by Install Time.";
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
            else if ((kDown & KEY_R) && !allGames.empty()) {
                std::string kw;
                if (promptSearchKeyword(kw)) {
                    if (!kw.empty()) {
                        if (hasAnyUnloadedName(allGames)) {
                            statusMsg = "Caching names, please wait...";
                            renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
                            gspWaitForVBlank();
                        }
                        ensureAllSMDHLoaded(allGames);
                    }
                    filterKw = kw;
                    games = buildFilteredGames(allGames, filterKw);
                    cursor = 0;
                    if (filterKw.empty()) {
                        statusMsg = "Filter cleared.";
                    }
                    else if (games.empty()) {
                        statusMsg = "No matches: " + filterKw;
                    }
                    else {
                        statusMsg = "Matched " + std::to_string(games.size()) + " game(s).";
                    }
                }
                else {
                    statusMsg = "Search canceled.";
                }
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
            else if ((kDown & KEY_B) && !filterKw.empty()) {
                filterKw.clear();
                games = allGames;
                cursor = 0;
                statusMsg = "Filter cleared.";
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
            else if ((kDown & KEY_A) && !games.empty()) {
                if (g_nameCacheDirty) {
                    saveNameCache(allGames);
                }
                statusMsg = "Launching...";
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
                gspWaitForVBlank();
                if (R_SUCCEEDED(amRes)) {
                    amExit();
                    amRes = -1;
                }
                if (launchTitle(games[cursor].titleId, statusMsg)) {
                    while (aptMainLoop()) {
                        gspWaitForVBlank();
                    }
                    break;
                }
                else {
                    amRes = amInit();
                    renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
                }
            }
            else if ((kDown & KEY_X) && !games.empty()) {
                if (!games[cursor].lumaChecked) {
                    bool hasL = lumaTitleDirHasOtherEntries(games[cursor].titleIdStr);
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
                renderUI(games, cursor, sortMode, filterKw, confirmDelete, statusMsg);
            }
        }
        gspWaitForVBlank();
    }
    if (g_nameCacheDirty) {
        saveNameCache(allGames);
    }
    if (R_SUCCEEDED(amRes)) amExit();
    gfxExit();
    return 0;
}
