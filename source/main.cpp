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

void drawMedChar(u8* fb, int x, int y, char ch, Color c) {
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

void drawMedText(u8* fb, int x, int y, const std::string& text, Color c) {
    int curX = x;
    for (char ch : text) {
        if (curX + 12 > SCREEN_W) break;
        drawMedChar(fb, curX, y, ch, c);
        curX += 12;
    }
}

// 绘制 24x24 RGB565 Morton 瓦片图标（缩放为 14x14 适配列表行高）
void drawSmallIcon(u8* fb, int dstX, int dstY, const u16* iconData, bool hasIcon) {
    const int dstSize = 14;
    if (!hasIcon || !iconData) {
        // 无图标时绘制一个灰蓝色小方块占位
        drawRect(fb, dstX, dstY, dstSize, dstSize, {55, 65, 85});
        drawRect(fb, dstX + 2, dstY + 2, dstSize - 4, dstSize - 4, {35, 42, 56});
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

    // 24x24 图标由 3x3 个 8x8 瓦片组成
    for (int dy = 0; dy < dstSize; ++dy) {
        int py = dstY + dy;
        if (py < 0 || py >= SCREEN_H) continue;
        int sy = (dy * 24) / dstSize;
        int ty = sy / 8;
        int inY = sy % 8;

        for (int dx = 0; dx < dstSize; ++dx) {
            int px = dstX + dx;
            if (px < 0 || px >= SCREEN_W) continue;
            int sx = (dx * 24) / dstSize;
            int tx = sx / 8;
            int inX = sx % 8;

            int tileIdx = ty * 3 + tx;
            int inTile = tileOrder[inY * 8 + inX];
            u16 rgb565 = iconData[tileIdx * 64 + inTile];

            u8 r = (u8)(((rgb565 >> 11) & 0x1F) * 255 / 31);
            u8 g = (u8)(((rgb565 >> 5)  & 0x3F) * 255 / 63);
            u8 b = (u8)(( rgb565        & 0x1F) * 255 / 31);

            int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
            fb[idx + 0] = b;
            fb[idx + 1] = g;
            fb[idx + 2] = r;
        }
    }
}

struct GameEntry {
    u64 titleId;
    std::string titleIdStr;
    std::string name;
    bool hasIcon;
    u16 smallIcon[24 * 24]; // 1152 字节
};

// 从游戏 SMDH 的 0x2040 偏移处直接读取 24x24 小图标
static Result g_iconErr = 0;

// 自动扫描 SD 卡 Nintendo 3DS 目录并从 NCCH ExeFS 读取 24x24 SMDH 小图标
bool loadGameSmallIcon(u64 titleId, u16* outIcon) {
    static std::string cachedContentBase = "";

    // 首次调用时自动定位 sdmc:/Nintendo 3DS/<ID0>/<ID1>/title/00040000
    if (cachedContentBase.empty()) {
        Handle dir1 = 0;
        FS_Archive sdmcArch = 0;
        if (R_SUCCEEDED(FSUSER_OpenArchive(&sdmcArch, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, "")))) {
            if (R_SUCCEEDED(FSUSER_OpenDirectory(&dir1, sdmcArch, fsMakePath(PATH_ASCII, "/Nintendo 3DS")))) {
                FS_DirectoryEntry ent1[8];
                u32 read1 = 0;
                while (R_SUCCEEDED(FSDIR_Read(dir1, &read1, 8, ent1)) && read1 > 0 && cachedContentBase.empty()) {
                    for (u32 i = 0; i < read1; ++i) {
                        if (!(ent1[i].attributes & FS_ATTRIBUTE_DIRECTORY)) continue;
                        char id0[40] = {0};
                        for (int k = 0; k < 32 && ent1[i].name[k]; ++k) id0[k] = (char)(ent1[i].name[k] & 0x7F);
                        if (strlen(id0) != 32) continue;

                        std::string p1 = std::string("/Nintendo 3DS/") + id0;
                        Handle dir2 = 0;
                        if (R_SUCCEEDED(FSUSER_OpenDirectory(&dir2, sdmcArch, fsMakePath(PATH_ASCII, p1.c_str())))) {
                            FS_DirectoryEntry ent2[8];
                            u32 read2 = 0;
                            while (R_SUCCEEDED(FSDIR_Read(dir2, &read2, 8, ent2)) && read2 > 0 && cachedContentBase.empty()) {
                                for (u32 j = 0; j < read2; ++j) {
                                    if (!(ent2[j].attributes & FS_ATTRIBUTE_DIRECTORY)) continue;
                                    char id1[40] = {0};
                                    for (int k = 0; k < 32 && ent2[j].name[k]; ++k) id1[k] = (char)(ent2[j].name[k] & 0x7F);
                                    if (strlen(id1) == 32) {
                                        cachedContentBase = "sdmc:" + p1 + "/" + id1 + "/title/00040000";
                                        break;
                                    }
                                }
                            }
                            FSDIR_Close(dir2);
                        }
                    }
                }
                FSDIR_Close(dir1);
            }
            FSUSER_CloseArchive(sdmcArch);
        }
    }

    if (cachedContentBase.empty()) return false;

    char lowTidBuf[16];
    snprintf(lowTidBuf, sizeof(lowTidBuf), "%08lx", (unsigned long)(titleId & 0xFFFFFFFF));
    std::string contentDir = cachedContentBase + "/" + lowTidBuf + "/content";

    // 遍历 content 目录下的 .app 文件，寻找包含 "NCCH" 头的 00000000.app 主程序
    FS_Archive sdmcArch = 0;
    if (R_FAILED(FSUSER_OpenArchive(&sdmcArch, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, "")))) return false;

    std::string relDir = contentDir.substr(5); // 去掉 "sdmc:"
    Handle cDir = 0;
    bool found = false;

    if (R_SUCCEEDED(FSUSER_OpenDirectory(&cDir, sdmcArch, fsMakePath(PATH_ASCII, relDir.c_str())))) {
        FS_DirectoryEntry ents[16];
        u32 nRead = 0;
        while (R_SUCCEEDED(FSDIR_Read(cDir, &nRead, 16, ents)) && nRead > 0 && !found) {
            for (u32 i = 0; i < nRead; ++i) {
                char fname[32] = {0};
                for (int k = 0; k < 24 && ents[i].name[k]; ++k) fname[k] = (char)(ents[i].name[k] & 0x7F);
                std::string fn(fname);
                if (fn.size() < 4 || (fn.substr(fn.size() - 4) != ".app" && fn.substr(fn.size() - 4) != ".APP")) continue;

                std::string fullPath = contentDir + "/" + fn;
                FILE* f = fopen(fullPath.c_str(), "rb");
                if (!f) continue;

                // 读取 NCCH 头 (偏移 0x100 处为 "NCCH"，0x1A0 为 exefsOffset 单位 0x200 字节)
                u8 ncchHdr[0x200];
                if (fread(ncchHdr, 1, 0x200, f) == 0x200 && memcmp(ncchHdr + 0x100, "NCCH", 4) == 0) {
                    u32 exefsOffsetUnits = 0;
                    memcpy(&exefsOffsetUnits, ncchHdr + 0x1A0, sizeof(u32));
                    if (exefsOffsetUnits > 0) {
                        u64 exefsBase = (u64)exefsOffsetUnits * 0x200ULL;
                        // 读取 ExeFS 文件表 (最多 10 个条目，每个 16 字节：8字节文件名 + 4字节偏移 + 4字节大小)
                        u8 exefsHdr[0x200];
                        if (fseek(f, (long)exefsBase, SEEK_SET) == 0 && fread(exefsHdr, 1, 0x200, f) == 0x200) {
                            for (int slot = 0; slot < 10; ++slot) {
                                const u8* entry = exefsHdr + slot * 16;
                                if (memcmp(entry, "icon", 4) == 0 && entry[4] == 0) {
                                    u32 iconOff = 0, iconSize = 0;
                                    memcpy(&iconOff, entry + 8, sizeof(u32));
                                    memcpy(&iconSize, entry + 12, sizeof(u32));
                                    if (iconSize >= 0x36C0) {
                                        u64 smdhPos = exefsBase + 0x200ULL + (u64)iconOff;
                                        char magic[4] = {0};
                                        if (fseek(f, (long)smdhPos, SEEK_SET) == 0 && fread(magic, 1, 4, f) == 4 && memcmp(magic, "SMDH", 4) == 0) {
                                            if (fseek(f, (long)(smdhPos + 0x2040), SEEK_SET) == 0 && fread(outIcon, 1, 0x480, f) == 0x480) {
                                                found = true;
                                            }
                                        }
                                    }
                                    break;
                                }
                            }
                        }
                    }
                }
                fclose(f);
                if (found) break;
            }
        }
        FSDIR_Close(cDir);
    }
    FSUSER_CloseArchive(sdmcArch);
    return found;
}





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
                    std::string dispName = customNames.count(tidStr) ? customNames[tidStr] : tidStr;
                    GameEntry entry;
                    entry.titleId = tid;
                    entry.titleIdStr = tidStr;
                    entry.name = dispName;
                    entry.hasIcon = loadGameSmallIcon(tid, entry.smallIcon);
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

    char headerBuf[48];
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

            drawSmallIcon(fb, 24, rowY - 1, games[i].smallIcon, games[i].hasIcon);

            std::string dispName = games[i].name;
            if (dispName.size() > 29) dispName = dispName.substr(0, 29);
            drawMedText(fb, 42, rowY, dispName, isSelected ? COL_YELLOW : COL_WHITE);

            rowY += 15;
        }
    }

    drawRect(fb, 8, 191, 384, 1, COL_GRAY);

    if (confirmDelete && !games.empty()) {
        drawMedText(fb, 10, 196, "ID:" + games[cursor].titleIdStr, COL_YELLOW);
        drawMedText(fb, 10, 214, "[X]CONFIRM DELETE   [B]Cancel", COL_RED);
    } else {
        if (!games.empty()) {
            char idBuf[64];
            snprintf(idBuf, sizeof(idBuf), "ID:%s E:%08lX", games[cursor].titleIdStr.c_str(), (unsigned long)g_iconErr);
            drawMedText(fb, 10, 196, idBuf, COL_GRAY);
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
