#include <3ds.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

extern const u8 default_font_bin[];

static const int SCREEN_W = 400;
static const int SCREEN_H = 240;

struct Color { u8 r, g, b; };

static const Color COL_BG      = { 18,  22,  30};
static const Color COL_WHITE   = {240, 240, 240};
static const Color COL_CYAN    = { 80, 220, 255};
static const Color COL_GREEN   = { 80, 240, 120};
static const Color COL_YELLOW  = {255, 220,  60};
static const Color COL_GRAY    = {140, 150, 165};
static const Color COL_RED     = {255,  90,  90};
static const Color COL_SEL_BG  = { 40,  55,  80};
static const Color COL_WARN_BG = { 90,  25,  25};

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
    } else {
        u32 a = alpha;
        u32 inv = 255 - a;
        fb[idx + 0] = (u8)((c.b * a + fb[idx + 0] * inv) / 255);
        fb[idx + 1] = (u8)((c.g * a + fb[idx + 1] * inv) / 255);
        fb[idx + 2] = (u8)((c.r * a + fb[idx + 2] * inv) / 255);
    }
}

void drawSysGlyph(u8* fb, int dstX, int dstY, const fontGlyphPos_s& gpos, Color c, float scale) {
    const u8* sheet = (const u8*)fontGetGlyphSheetTex(NULL, gpos.sheetIndex);
    if (!sheet) return;

    TGLP_s* tglp = fontGetGlyphInfo(NULL);
    int sheetW = tglp->sheetWidth;
    int sheetH = tglp->sheetHeight;
    if (sheetW <= 0 || sheetH <= 0) return;

    // 3DS GPU 纹理坐标 V 轴原点在左下角（v=1 为纹理顶部），因此需要用 1.0f - v 转换为自上而下的像素行号
    int srcX0 = (int)(gpos.texcoord.left   * sheetW + 0.5f);
    int srcX1 = (int)(gpos.texcoord.right  * sheetW + 0.5f);
    int srcY0 = (int)((1.0f - gpos.texcoord.top)    * sheetH + 0.5f);
    int srcY1 = (int)((1.0f - gpos.texcoord.bottom) * sheetH + 0.5f);

    if (srcX0 > srcX1) std::swap(srcX0, srcX1);
    if (srcY0 > srcY1) std::swap(srcY0, srcY1);

    int gw = srcX1 - srcX0;
    int gh = srcY1 - srcY0;
    if (gw <= 0 || gh <= 0) return;

    int drawW = std::max(1, (int)(gw * scale + 0.5f));
    int drawH = std::max(1, (int)(gh * scale + 0.5f));

    // 标准 3DS PICA200 8x8 Morton Z-order 查找表 (x 占 bit 0,2,4；y 占 bit 1,3,5)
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

            // 3DS 系统共享字库固定为 GPU_A4 (每像素 4 bit，每 8x8 瓦片 32 字节)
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
void drawMedText(u8* fb, int x, int y, const std::string& text, Color c, int maxX = SCREEN_W - 8) {
    if (!g_hasSysFont) {
        int curX = x;
        for (char ch : text) {
            if (curX + 12 > maxX) break;
            drawAsciiFallbackChar(fb, curX, y, ch, c);
            curX += 12;
        }
        return;
    }

    const float scale = 0.50f;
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

        // 3DS BCFNT 的 vtxcoord.top 是相对基线的顶部偏移（通常为负数，如 -18），直接相加即为屏幕 Y
        int drawX = (int)(curX + gpos.vtxcoord.left + 0.5f);
        int drawY = y + baselineOffset + (int)(gpos.vtxcoord.top + 0.5f);
        drawSysGlyph(fb, drawX, drawY, gpos, c, scale);

        curX += adv;
    }
}



struct __attribute__((packed)) SMDHTitle {
    u16 shortDescription[0x40]; // 0x80 bytes
    u16 longDescription[0x80];  // 0x100 bytes
    u16 publisher[0x40];        // 0x80 bytes
}; // 总计 0x200 bytes

struct __attribute__((packed)) SMDH {
    char magic[4];              // 0x00: "SMDH"
    u16 version;                // 0x04
    u16 reserved1;              // 0x06
    SMDHTitle titles[16];       // 0x08 ~ 0x2008 (16 * 0x200 = 0x2000 bytes)
    u8 settings[0x30];          // 0x2008
    u8 reserved2[0x8];          // 0x2038
    u8 smallIcon[0x480];        // 0x2040
    u8 largeIcon[0x1200];       // 0x24C0 ~ 0x36C0
};

// 高容错 UTF-16LE 转 UTF-8（遇到非法字符自动跳过而非整体失败）
std::string utf16ToUtf8Clean(const u16* utf16, size_t maxChars) {
    std::string out;
    out.reserve(maxChars * 3);

    for (size_t i = 0; i < maxChars; ++i) {
        u16 ch = utf16[i];
        if (ch == 0x0000) break;

        if (ch == '\n' || ch == '\r' || ch == '\t') {
            out.push_back(' ');
            continue;
        }

        u32 cp = ch;
        // 处理 UTF-16 代理对 (Emoji / 扩展汉字)
        if (ch >= 0xD800 && ch <= 0xDBFF && (i + 1) < maxChars) {
            u16 low = utf16[i + 1];
            if (low >= 0xDC00 && low <= 0xDFFF) {
                cp = 0x10000 + (((u32)(ch - 0xD800) << 10) | (u32)(low - 0xDC00));
                i++;
            } else {
                continue; // 跳过孤立高代理项
            }
        } else if (ch >= 0xDC00 && ch <= 0xDFFF) {
            continue; // 跳过孤立低代理项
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


// 尝试从指定介质 (MEDIATYPE_SD / MEDIATYPE_NAND) 读取 SMDH
static Result g_lastSmdhErr = 0;

bool tryReadSMDH(u64 titleId, FS_MediaType mediaType, SMDH& outSmdh) {
    u32 archivePathData[4] = {
        (u32)mediaType,
        (u32)(titleId & 0xFFFFFFFF),
        (u32)(titleId >> 32),
        0
    };
    FS_Path archivePath = { PATH_BINARY, sizeof(archivePathData), archivePathData };

    // 3DS 标准 ExeFS 低路径结构体 (严格 20 字节):
    // type = 2 (ExeFS), index = 0, name = "icon\0\0\0\0" (0x6E6F6369)
    struct __attribute__((packed)) ExeFsLowPath {
        u32 type;
        u32 index;
        char name[12];
    };
    ExeFsLowPath lowPathData;
    memset(&lowPathData, 0, sizeof(lowPathData));
    lowPathData.type = 2; // ExeFS
    memcpy(lowPathData.name, "icon", 4);

    FS_Path filePath = { PATH_BINARY, sizeof(lowPathData), &lowPathData };

    Handle fileHandle = 0;
    Result res = FSUSER_OpenFileDirectly(&fileHandle, ARCHIVE_SAVEDATA_AND_CONTENT, archivePath, filePath, FS_OPEN_READ, 0);
    if (R_FAILED(res)) {
        g_lastSmdhErr = res;
        return false;
    }

    u32 bytesRead = 0;
    res = FSFILE_Read(fileHandle, &bytesRead, 0, &outSmdh, sizeof(SMDH));
    FSFILE_Close(fileHandle);

    if (R_FAILED(res) || bytesRead != sizeof(SMDH) || memcmp(outSmdh.magic, "SMDH", 4) != 0) {
        g_lastSmdhErr = res;
        return false;
    }
    return true;
}

std::string readTitleNameFromSystem(u64 titleId) {
    SMDH smdh;
    memset(&smdh, 0, sizeof(SMDH));

    // 优先查 SD 卡，失败则查 NAND
    if (!tryReadSMDH(titleId, MEDIATYPE_SD, smdh) && !tryReadSMDH(titleId, MEDIATYPE_NAND, smdh)) {
        return "";
    }

    // 语言优先级：简体中文(6) -> 繁体中文(11) -> 英文(1) -> 日文(0) -> 其他所有槽位
    static const int langPriority[] = { 6, 11, 1, 0, 2, 3, 4, 5, 7, 8, 9, 10, 12, 13, 14, 15 };

    // 第一轮：优先提取短标题 (shortDescription)
    for (int lang : langPriority) {
        std::string name = utf16ToUtf8Clean(smdh.titles[lang].shortDescription, 0x40);
        if (!name.empty()) return name;
    }

    // 第二轮：若所有短标题均为空，回退提取长标题 (longDescription)
    for (int lang : langPriority) {
        std::string name = utf16ToUtf8Clean(smdh.titles[lang].longDescription, 0x80);
        if (!name.empty()) return name;
    }

    return "";
}


struct GameEntry {
    u64 titleId;
    std::string titleIdStr;
    std::string name;
};

std::unordered_map<std::string, std::string> loadCustomNames() {
    std::unordered_map<std::string, std::string> map;
    FILE* f = fopen("sdmc:/3ds/titles.txt", "r");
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
    auto customNames = loadCustomNames();
    std::unordered_map<u64, GameEntry> installedMap;
    std::vector<u64> installedOrder;

    u64 selfTid = 0;
    APT_GetProgramID(&selfTid);

    u32 count = 0;
    if (R_SUCCEEDED(AM_GetTitleCount(MEDIATYPE_SD, &count)) && count > 0) {
        std::vector<u64> tids(count);
        u32 readCount = 0;
        if (R_SUCCEEDED(AM_GetTitleList(&readCount, MEDIATYPE_SD, count, tids.data()))) {
            for (u32 i = 0; i < readCount; ++i) {
                u64 tid = tids[i];
                if (tid == selfTid || tid == 0x0004000000F3DB50ULL) {
                    continue;
                }
                if ((tid >> 32) == 0x00040000ULL) {
                    std::string tidStr = formatTitleId(tid);
                    std::string dispName;

                    if (customNames.count(tidStr)) {
                        dispName = customNames[tidStr];
                    } else {
                        dispName = readTitleNameFromSystem(tid);
// 2. 若系统未读取到，再尝试读取 titles.txt 作为补充
if (dispName.empty() && customNames.count(tidStr)) {
    dispName = customNames[tidStr];
}

// 3. 最终保底显示 16 位 Title ID
if (dispName.empty()) {
    dispName = tidStr;
}
                    }

                    installedMap[tid] = { tid, tidStr, dispName };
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
                                        memcpy(&w1, buf.data() + offset + 8,  sizeof(u32));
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
    } else {
        char buf[32];
        snprintf(buf, sizeof(buf), "NoExt:%08lX", archRes);
        g_ptmStatus = std::string(buf);
        for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
            result.push_back(installedMap[installedOrder[i]]);
        }
    }

    return result;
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

bool deleteTitleAndTicket(u64 titleId, std::string& msg) {
    Result resTitle = AM_DeleteTitle(MEDIATYPE_SD, titleId);
    Result resTicket = AM_DeleteTicket(titleId);
    if (R_FAILED(resTitle) && R_FAILED(resTicket)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Err: %08lX", resTitle);
        msg = std::string(buf);
        return false;
    }
    msg = "Deleted Title & Ticket!";
    return true;
}

void renderUI(const std::vector<GameEntry>& games, int cursor, bool confirmDelete, const std::string& statusMsg) {
    u16 fbW = 0, fbH = 0;
    u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fbW, &fbH);
    clearScreen(fb, COL_BG);

    char headerBuf[64];
    snprintf(headerBuf, sizeof(headerBuf), "Games (%d/%d) %s", games.empty() ? 0 : cursor + 1, (int)games.size(), g_ptmStatus.c_str());

    drawMedText(fb, 10, 4, headerBuf, COL_CYAN);
    drawRect(fb, 8, 19, 384, 1, COL_GRAY);

    if (games.empty()) {
        drawMedText(fb, 20, 95, "No SD Games Found.", COL_GRAY);
    } else {
        int maxVisible = 11;
        int startIdx = 0;
        if (cursor >= maxVisible) startIdx = cursor - maxVisible + 1;
        int endIdx = std::min((int)games.size(), startIdx + maxVisible);

        int rowY = 23;
        for (int i = startIdx; i < endIdx; ++i) {
            bool isSelected = (i == cursor);
            if (isSelected) {
                drawRect(fb, 8, rowY - 1, 384, 14, confirmDelete ? COL_WARN_BG : COL_SEL_BG);
                drawMedText(fb, 10, rowY, ">", COL_YELLOW);
            }

            drawMedText(fb, 26, rowY, games[i].name, isSelected ? COL_YELLOW : COL_WHITE, 388);

            rowY += 15;
        }
    }

    drawRect(fb, 8, 191, 384, 1, COL_GRAY);

    if (confirmDelete && !games.empty()) {
        drawMedText(fb, 10, 196, "ID:" + games[cursor].titleIdStr, COL_YELLOW);
        drawMedText(fb, 10, 214, "[X]CONFIRM DELETE   [B]Cancel", COL_RED);
    } else {
        if (!games.empty()) {
            drawMedText(fb, 10, 196, "ID:" + games[cursor].titleIdStr, COL_GRAY);
        }
        if (!statusMsg.empty()) {
            drawMedText(fb, 10, 214, statusMsg, COL_GREEN);
        } else {
            drawMedText(fb, 10, 214, "[A]Run [X]Del [L/R]Pg [START]Exit", COL_WHITE);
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
    auto games = R_SUCCEEDED(amRes) ? loadRecentGames() : decltype(loadRecentGames())();
    std::string statusMsg = R_SUCCEEDED(amRes) ? "" : "amInit failed!";

    int cursor = 0;
    bool confirmDelete = false;
    renderUI(games, cursor, confirmDelete, statusMsg);

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        if (kDown & KEY_START) break;

        if (confirmDelete) {
            if (kDown & KEY_X) {
                if (!games.empty() && deleteTitleAndTicket(games[cursor].titleId, statusMsg)) {
                    games.erase(games.begin() + cursor);
                    if (cursor >= (int)games.size() && cursor > 0) cursor--;
                }
                confirmDelete = false;
                renderUI(games, cursor, confirmDelete, statusMsg);
            } else if (kDown & KEY_B) {
                confirmDelete = false;
                statusMsg = "Canceled.";
                renderUI(games, cursor, confirmDelete, statusMsg);
            }
        } else {
            if ((kDown & KEY_UP) && !games.empty()) {
                cursor = (cursor - 1 + (int)games.size()) % (int)games.size();
                statusMsg.clear();
                renderUI(games, cursor, confirmDelete, statusMsg);
            } else if ((kDown & KEY_DOWN) && !games.empty()) {
                cursor = (cursor + 1) % (int)games.size();
                statusMsg.clear();
                renderUI(games, cursor, confirmDelete, statusMsg);
            } else if ((kDown & KEY_L) && !games.empty()) {
                cursor = std::max(0, cursor - 11);
                statusMsg.clear();
                renderUI(games, cursor, confirmDelete, statusMsg);
            } else if ((kDown & KEY_R) && !games.empty()) {
                cursor = std::min((int)games.size() - 1, cursor + 11);
                statusMsg.clear();
                renderUI(games, cursor, confirmDelete, statusMsg);
            } else if ((kDown & KEY_A) && !games.empty()) {
                statusMsg = "Launching...";
                renderUI(games, cursor, confirmDelete, statusMsg);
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
                } else {
                    amRes = amInit();
                    renderUI(games, cursor, confirmDelete, statusMsg);
                }
            } else if ((kDown & KEY_X) && !games.empty()) {
                confirmDelete = true;
                statusMsg.clear();
                renderUI(games, cursor, confirmDelete, statusMsg);
            }
        }
        gspWaitForVBlank();
    }

    if (R_SUCCEEDED(amRes)) amExit();
    gfxExit();
    return 0;
}
