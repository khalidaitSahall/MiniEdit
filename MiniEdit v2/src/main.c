/* MiEit-Pro - Full Single-File Win32 Editor
* Build: zig cc main.c -o MiEit.exe -O2 -s -static -target x86_64-windows-gnu -Wl,--subsystem,windows -lgdi32 -luser32 -lkernel32
*/
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>
#include <ctype.h>

#define ED_MAX_LINE 2048
#define ED_MAX_TABS 8
#define ED_MAX_UNDO 50
#define ED_GUTTER_W 56
#define ED_HEADER_H 24
#define ED_TABBAR_H 28
#define ED_BOTTOM_H 38
#define ED_STATUS_H 20
#define ED_HSCROLL_H 16
#define ED_SCROLL_W 14
#define ED_FONT_MIN 10
#define ED_FONT_MAX 28

enum {
    IDM_NEW = 101, IDM_OPEN = 102, IDM_SAVE = 103, IDM_SAVEAS = 104, IDM_EXIT = 105,
        IDM_DARK = 201, IDM_ZOOMIN = 203, IDM_ZOOMOUT = 204, IDM_WRAP = 206,
            IDM_STATS = 304, IDM_UNDO = 307, IDM_FIND = 308, IDM_HEX = 309,
                IDM_ENC_UTF8 = 310, IDM_ENC_1256 = 311, IDM_ENC_1252 = 312, IDM_ENC_UTF16 = 313,
                    IDM_CLOSETAB = 402,
                        IDM_CTX_COPY = 501, IDM_CTX_CUT = 502, IDM_CTX_PASTE = 503, IDM_CTX_SELECTALL = 504,
                            ID_FIND_NEXT = 9002, ID_FIND_CLOSE = 9003, ID_FIND_REPLACE = 9004, ID_FIND_REPLACE_ALL = 9005
                            };
                            
                            enum { LANG_TXT = 0, LANG_HTML = 1, LANG_CSS = 2, LANG_JS = 3, LANG_RUST = 4, LANG_C = 5, LANG_CPP = 6, LANG_PY = 7, LANG_JAVA = 8, LANG_ZIG = 9 };
                            
                            typedef struct {
                                char file[MAX_PATH];
                                    char **lines;
                                        unsigned char *cmt;
                                            int lineCount, lineCap;
                                                int caretLine, caretCol, scrollY, scrollX;
                                                    int dirty, selActive, selL1, selC1, selL2, selC2;
                                                    } Buf;
                                                    
                                                    typedef struct {
                                                        HWND hwnd, findDlg, findEdit, replaceEdit;
                                                            Buf tabs[ED_MAX_TABS];
                                                                int tabCount, curTab;
                                                                    HFONT font, fontSmall;
                                                                        int fontSize, lineH, charW;
                                                                            int dark, hexMode, encoding, hexOff, hexNibble, wrap;
                                                                                int hoverLine, hoverBtn, hoverTab, hoverClose, hoverHdr;
                                                                                    int scrollDrag, scrollDragY, scrollDragScroll;
                                                                                        int hScrollDrag, hScrollDragX, hScrollDragScroll;
                                                                                            int dragging, dragL, dragC;
                                                                                                char findText[256], replaceText[256];
                                                                                                    int findTotal, findCur;
                                                                                                        char *undoText[ED_MAX_UNDO];
                                                                                                            int undoTab[ED_MAX_UNDO], undoTop;
                                                                                                                int maxLineWCache, maxLineWDirty, synDirty;
                                                                                                                    DWORD lastUndoTick;
                                                                                                                        int undoTyping;
                                                                                                                            char status[512];
                                                                                                                            char langTag[16]; /* current keyboard layout, e.g. AR / FR / EN (from WM_INPUTLANGCHANGE) */
                                                                                                                        } Editor;
                                                                                                                        
                                                                                                                        static Editor E;
                                                                                                                        
                                                                                                                        static Buf *CurBuf(void) { return &E.tabs[E.curTab]; }
                                                                                                                        static void TouchEdit(void) { E.maxLineWDirty = 1; E.synDirty = 1; }
                                                                                                                        
                                                                                                                        static void UpdateStatus(void);
                                                                                                                        static void UpdateInputLang(void) {
                                                                                                                            HKL hkl = GetKeyboardLayout(0);
                                                                                                                            LANGID lid = LOWORD((DWORD_PTR)hkl);
                                                                                                                            wchar_t wtag[16] = {0};
                                                                                                                            if (GetLocaleInfoW(MAKELCID(lid, SORT_DEFAULT), LOCALE_SISO639LANGNAME, wtag, 16) > 0) {
                                                                                                                                char a[16] = {0};
                                                                                                                                WideCharToMultiByte(CP_UTF8, 0, wtag, -1, a, 16, NULL, NULL);
                                                                                                                                for (int i = 0; a[i]; i++) if (a[i] >= 'a' && a[i] <= 'z') a[i] -= 32;
                                                                                                                                strncpy(E.langTag, a, 15);
                                                                                                                                E.langTag[15] = 0;
                                                                                                                            } else { strncpy(E.langTag, "??", 15); E.langTag[15] = 0; }
                                                                                                                        }
                                                                                                                        static void EnsureCaretVisible(void);
                                                                                                                        static void DoFind(void);
                                                                                                                        static void DoSaveAs(void);
                                                                                                                        static int DoSaveTab(Buf *b);
                                                                                                                        
                                                                                                                        static int Utf8CharLen(unsigned char c) {
                                                                                                                            if ((c & 0x80) == 0) return 1;
                                                                                                                            if ((c & 0xE0) == 0xC0) return 2;
                                                                                                                            if ((c & 0xF0) == 0xE0) return 3;
                                                                                                                            if ((c & 0xF8) == 0xF0) return 4;
                                                                                                                            return 1;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int Utf8ToWide(const char *u, wchar_t *o, int cap) {
                                                                                                                            if (!u || cap <= 0) { if (cap > 0) o[0] = 0; return 0; }
                                                                                                                            int n = MultiByteToWideChar(CP_UTF8, 0, u, -1, o, cap);
                                                                                                                            if (n <= 0) n = MultiByteToWideChar(CP_ACP, 0, u, -1, o, cap);
                                                                                                                            if (n <= 0) { o[0] = 0; return 0; }
                                                                                                                            return n - 1;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static char *WideToUtf8Alloc(const wchar_t *w, int wl) {
                                                                                                                            if (!w) return NULL;
                                                                                                                            if (wl < 0) wl = (int)wcslen(w);
                                                                                                                            int need = WideCharToMultiByte(CP_UTF8, 0, w, wl, NULL, 0, NULL, NULL);
                                                                                                                            if (need < 0) need = 0;
                                                                                                                            char *u = (char *)malloc((size_t)need + 1);
                                                                                                                            if (!u) return NULL;
                                                                                                                            if (need > 0) WideCharToMultiByte(CP_UTF8, 0, w, wl, u, need, NULL, NULL);
                                                                                                                            u[need] = 0;
                                                                                                                            return u;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int Buf_EnsureCap(Buf *b, int need) {
                                                                                                                            if (need <= b->lineCap) return 1;
                                                                                                                            int ncap = b->lineCap > 0 ? b->lineCap * 2 : 128;
                                                                                                                            while (ncap < need) ncap *= 2;
                                                                                                                            char **nl = (char **)realloc(b->lines, (size_t)ncap * sizeof(char *));
                                                                                                                            if (!nl) return 0;
                                                                                                                            unsigned char *nc = (unsigned char *)realloc(b->cmt, (size_t)ncap * sizeof(unsigned char));
                                                                                                                            if (!nc) { b->lines = nl; return 0; }
                                                                                                                            for (int i = b->lineCap; i < ncap; i++) { nl[i] = NULL; nc[i] = 0; }
                                                                                                                            b->lines = nl;
                                                                                                                            b->cmt = nc;
                                                                                                                            b->lineCap = ncap;
                                                                                                                            return 1;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static char *Buf_AllocLine(Buf *b, int idx) {
                                                                                                                            if (!b || idx < 0) return NULL;
                                                                                                                            if (!Buf_EnsureCap(b, idx + 1)) return NULL;
                                                                                                                            if (!b->lines[idx]) b->lines[idx] = (char *)calloc(1, ED_MAX_LINE);
                                                                                                                            return b->lines[idx];
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void Buf_FreeLines(Buf *b) {
                                                                                                                            if (!b) return;
                                                                                                                            if (b->lines) {
                                                                                                                                for (int i = 0; i < b->lineCap; i++) free(b->lines[i]);
                                                                                                                                free(b->lines);
                                                                                                                            }
                                                                                                                            free(b->cmt);
                                                                                                                            b->lines = NULL;
                                                                                                                            b->cmt = NULL;
                                                                                                                            b->lineCap = 0;
                                                                                                                            b->lineCount = 0;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void Buf_Init(Buf *b) {
                                                                                                                            Buf_FreeLines(b);
                                                                                                                            memset(b, 0, sizeof(Buf));
                                                                                                                            b->lineCount = 1;
                                                                                                                            Buf_AllocLine(b, 0);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static char *Buf_Join(const Buf *b) {
                                                                                                                            size_t total = 0;
                                                                                                                            for (int i = 0; i < b->lineCount; i++) {
                                                                                                                                total += b->lines[i] ? strlen(b->lines[i]) : 0;
                                                                                                                                if (i < b->lineCount - 1) total += 1;
                                                                                                                            }
                                                                                                                            char *buf = (char *)malloc(total + 1);
                                                                                                                            if (!buf) return NULL;
                                                                                                                            char *w = buf;
                                                                                                                            for (int i = 0; i < b->lineCount; i++) {
                                                                                                                                const char *ln = b->lines[i] ? b->lines[i] : "";
                                                                                                                                size_t l = strlen(ln);
                                                                                                                                memcpy(w, ln, l);
                                                                                                                                w += l;
                                                                                                                                if (i < b->lineCount - 1) *w++ = '\n';
                                                                                                                            }
                                                                                                                            *w = 0;
                                                                                                                            return buf;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void Buf_Split(Buf *b, const char *txt) {
                                                                                                                            Buf_FreeLines(b);
                                                                                                                            b->lineCount = 1;
                                                                                                                            Buf_AllocLine(b, 0);
                                                                                                                            if (!txt || !*txt) {
                                                                                                                                b->caretLine = 0; b->caretCol = 0; b->scrollY = 0; b->scrollX = 0;
                                                                                                                                TouchEdit();
                                                                                                                                return;
                                                                                                                            }
                                                                                                                            int idx = 0;
                                                                                                                            const char *p = txt;
                                                                                                                            while (*p) {
                                                                                                                                char *dst = Buf_AllocLine(b, idx);
                                                                                                                                if (!dst) break;
                                                                                                                                const char *nl = strchr(p, '\n');
                                                                                                                                size_t l = nl ? (size_t)(nl - p) : strlen(p);
                                                                                                                                if (l >= ED_MAX_LINE) l = ED_MAX_LINE - 1;
                                                                                                                                memcpy(dst, p, l);
                                                                                                                                dst[l] = 0;
                                                                                                                                size_t ll = strlen(dst);
                                                                                                                                while (ll > 0 && dst[ll - 1] == '\r') dst[--ll] = 0;
                                                                                                                                idx++;
                                                                                                                                if (!nl || nl[1] == 0) break;
                                                                                                                                p = nl + 1;
                                                                                                                            }
                                                                                                                            b->lineCount = idx > 0 ? idx : 1;
                                                                                                                            Buf_AllocLine(b, 0);
                                                                                                                            b->caretLine = 0; b->caretCol = 0; b->scrollY = 0; b->scrollX = 0;
                                                                                                                            TouchEdit();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void PushUndo(void) {
                                                                                                                            E.undoTyping = 0;
                                                                                                                            char *snap = Buf_Join(CurBuf());
                                                                                                                            if (!snap) return;
                                                                                                                            if (E.undoTop >= ED_MAX_UNDO) {
                                                                                                                                free(E.undoText[0]);
                                                                                                                                memmove(E.undoText, E.undoText + 1, (ED_MAX_UNDO - 1) * sizeof(char *));
                                                                                                                                memmove(E.undoTab, E.undoTab + 1, (ED_MAX_UNDO - 1) * sizeof(int));
                                                                                                                                E.undoTop = ED_MAX_UNDO - 1;
                                                                                                                            }
                                                                                                                            E.undoTab[E.undoTop] = E.curTab;
                                                                                                                            E.undoText[E.undoTop++] = snap;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void PushUndoTyping(void) {
                                                                                                                            DWORD now = GetTickCount();
                                                                                                                            if (E.undoTop > 0 && E.undoTyping && (now - E.lastUndoTick) < 1500) {
                                                                                                                                E.lastUndoTick = now;
                                                                                                                                return;
                                                                                                                            }
                                                                                                                            PushUndo();
                                                                                                                            E.undoTyping = 1;
                                                                                                                            E.lastUndoTick = now;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DoUndo(void) {
                                                                                                                            if (E.undoTop <= 0) return;
                                                                                                                            E.undoTyping = 0;
                                                                                                                            char *snap = E.undoText[--E.undoTop];
                                                                                                                            int st = E.undoTab[E.undoTop];
                                                                                                                            if (st >= 0 && st < E.tabCount) E.curTab = st;
                                                                                                                            Buf_Split(CurBuf(), snap);
                                                                                                                            CurBuf()->dirty = 1;
                                                                                                                            free(snap);
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int ContentTop(void) { return ED_HEADER_H + ED_TABBAR_H; }
                                                                                                                        static int ContentBottom(void) { RECT rc; GetClientRect(E.hwnd, &rc); return rc.bottom - ED_STATUS_H - ED_BOTTOM_H - ED_HSCROLL_H; }
                                                                                                                        static int HScrollTop(void) { RECT rc; GetClientRect(E.hwnd, &rc); return rc.bottom - ED_STATUS_H - ED_BOTTOM_H - ED_HSCROLL_H; }
                                                                                                                        static int BottomBarTop(void) { RECT rc; GetClientRect(E.hwnd, &rc); return rc.bottom - ED_STATUS_H - ED_BOTTOM_H; }
                                                                                                                        
                                                                                                                        static int VisibleLines(void) {
                                                                                                                            int h = ContentBottom() - ContentTop();
                                                                                                                            int v = h / (E.lineH > 0 ? E.lineH : 20);
                                                                                                                            return v < 1 ? 1 : v;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int CharsPerRow(void) {
                                                                                                                            RECT rc; GetClientRect(E.hwnd, &rc);
                                                                                                                            int w = rc.right - ED_GUTTER_W - ED_SCROLL_W - 8;
                                                                                                                            if (E.charW <= 0) return 80;
                                                                                                                            int v = w / E.charW;
                                                                                                                            return v < 10 ? 10 : v;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int SegCountLine(int li) {
                                                                                                                            if (!E.wrap) return 1;
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (li < 0 || li >= t->lineCount) return 1;
                                                                                                                            int len = t->lines[li] ? (int)strlen(t->lines[li]) : 0;
                                                                                                                            if (len == 0) return 1;
                                                                                                                            int cpr = CharsPerRow();
                                                                                                                            return (len + cpr - 1) / cpr;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int PrefixW(HDC hdc, const char *s, int byteCol) {
                                                                                                                            if (!s || byteCol <= 0) return 0;
                                                                                                                            int l = (int)strlen(s);
                                                                                                                            if (byteCol > l) byteCol = l;
                                                                                                                            if (byteCol <= 0) return 0;
                                                                                                                            char tmp[ED_MAX_LINE];
                                                                                                                            if (byteCol >= ED_MAX_LINE) byteCol = ED_MAX_LINE - 1;
                                                                                                                            memcpy(tmp, s, (size_t)byteCol);
                                                                                                                            tmp[byteCol] = 0;
                                                                                                                            wchar_t w[ED_MAX_LINE];
                                                                                                                            int wn = Utf8ToWide(tmp, w, ED_MAX_LINE);
                                                                                                                            SIZE sz = {0};
                                                                                                                            if (wn > 0) GetTextExtentPoint32W(hdc, w, wn, &sz);
                                                                                                                            return sz.cx;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int CaretX(HDC hdc, const char *line, int byteCol) {
                                                                                                                            if (byteCol <= 0 || !line) return ED_GUTTER_W;
                                                                                                                            if (E.wrap) {
                                                                                                                                int cpr = CharsPerRow();
                                                                                                                                int inSeg = byteCol % cpr;
                                                                                                                                if (inSeg <= 0) return ED_GUTTER_W;
                                                                                                                                int segStart = byteCol - inSeg;
                                                                                                                                int ll = (int)strlen(line);
                                                                                                                                if (segStart > ll) segStart = ll;
                                                                                                                                if (inSeg > ll - segStart) inSeg = ll - segStart;
                                                                                                                                return ED_GUTTER_W + PrefixW(hdc, line + segStart, inSeg);
                                                                                                                            }
                                                                                                                            return ED_GUTTER_W + PrefixW(hdc, line, byteCol) - CurBuf()->scrollX;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int MaxScrollX(void) {
                                                                                                                            if (E.wrap) return 0;
                                                                                                                            int mx = 0;
                                                                                                                            if (!E.maxLineWDirty) {
                                                                                                                                mx = E.maxLineWCache;
                                                                                                                            } else {
                                                                                                                                Buf *t = CurBuf();
                                                                                                                                HDC hdc = GetDC(E.hwnd);
                                                                                                                                if (hdc) {
                                                                                                                                    HFONT of = (HFONT)SelectObject(hdc, E.font);
                                                                                                                                    for (int i = 0; i < t->lineCount; i++) {
                                                                                                                                        const char *ln = t->lines[i] ? t->lines[i] : "";
                                                                                                                                        int wd = PrefixW(hdc, ln, (int)strlen(ln));
                                                                                                                                        if (wd > mx) mx = wd;
                                                                                                                                    }
                                                                                                                                    SelectObject(hdc, of);
                                                                                                                                    ReleaseDC(E.hwnd, hdc);
                                                                                                                                }
                                                                                                                                E.maxLineWCache = mx;
                                                                                                                                E.maxLineWDirty = 0;
                                                                                                                            }
                                                                                                                            RECT rc; GetClientRect(E.hwnd, &rc);
                                                                                                                            int vis = rc.right - ED_GUTTER_W - ED_SCROLL_W - 8;
                                                                                                                            int m = mx - vis;
                                                                                                                            return m < 0 ? 0 : m;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void ClampScrollX(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            int m = MaxScrollX();
                                                                                                                            if (t->scrollX > m) t->scrollX = m;
                                                                                                                            if (t->scrollX < 0) t->scrollX = 0;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void ClampScrollWithTotal(int totalLines) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            int vis = VisibleLines();
                                                                                                                            int mx = totalLines - vis;
                                                                                                                            if (mx < 0) mx = 0;
                                                                                                                            if (t->scrollY > mx) t->scrollY = mx;
                                                                                                                            if (t->scrollY < 0) t->scrollY = 0;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void ClampScroll(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            int totalLines = t->lineCount;
                                                                                                                            if (E.hexMode) {
                                                                                                                                size_t bytes = 0;
                                                                                                                                for (int i = 0; i < t->lineCount; i++) {
                                                                                                                                    bytes += t->lines[i] ? strlen(t->lines[i]) : 0;
                                                                                                                                    if (i < t->lineCount - 1) bytes += 1;
                                                                                                                                }
                                                                                                                                totalLines = bytes ? (int)((bytes + 15) / 16) : 1;
                                                                                                                            }
                                                                                                                            ClampScrollWithTotal(totalLines);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void EnsureCaretVisible(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (!E.wrap) {
                                                                                                                                RECT rc; GetClientRect(E.hwnd, &rc);
                                                                                                                                int visW = rc.right - ED_GUTTER_W - ED_SCROLL_W - 8;
                                                                                                                                HDC hdc = GetDC(E.hwnd);
                                                                                                                                if (hdc) {
                                                                                                                                    HFONT of = (HFONT)SelectObject(hdc, E.font);
                                                                                                                                    const char *ln = (t->caretLine < t->lineCount && t->lines[t->caretLine]) ? t->lines[t->caretLine] : "";
                                                                                                                                    int cxp = PrefixW(hdc, ln, t->caretCol);
                                                                                                                                    SelectObject(hdc, of);
                                                                                                                                    ReleaseDC(E.hwnd, hdc);
                                                                                                                                    if (cxp < t->scrollX) t->scrollX = cxp;
                                                                                                                                    if (cxp > t->scrollX + visW - E.charW) t->scrollX = cxp - visW + E.charW;
                                                                                                                                }
                                                                                                                                ClampScrollX();
                                                                                                                            }
                                                                                                                            if (t->caretLine < t->scrollY) t->scrollY = t->caretLine;
                                                                                                                            int vis = VisibleLines();
                                                                                                                            if (t->caretLine >= t->scrollY + vis) t->scrollY = t->caretLine - vis + 1;
                                                                                                                            ClampScroll();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void NormSel(const Buf *t, int *l1, int *c1, int *l2, int *c2) {
                                                                                                                            *l1 = t->selL1; *c1 = t->selC1; *l2 = t->selL2; *c2 = t->selC2;
                                                                                                                            if (*l1 > *l2 || (*l1 == *l2 && *c1 > *c2)) {
                                                                                                                                int tmp = *l1; *l1 = *l2; *l2 = tmp;
                                                                                                                                tmp = *c1; *c1 = *c2; *c2 = tmp;
                                                                                                                            }
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DeleteSel(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (!t->selActive) return;
                                                                                                                            int l1, c1, l2, c2;
                                                                                                                            NormSel(t, &l1, &c1, &l2, &c2);
                                                                                                                            char *s1 = Buf_AllocLine(t, l1);
                                                                                                                            char *s2 = Buf_AllocLine(t, l2);
                                                                                                                            if (!s1 || !s2) return;
                                                                                                                            if (l1 == l2) {
                                                                                                                                int len = (int)strlen(s1);
                                                                                                                                if (c1 < 0) c1 = 0;
                                                                                                                                if (c2 > len) c2 = len;
                                                                                                                                if (c2 > c1) memmove(s1 + c1, s1 + c2, (size_t)(len - c2 + 1));
                                                                                                                            } else {
                                                                                                                                int len2 = (int)strlen(s2);
                                                                                                                                if (c1 < 0) c1 = 0;
                                                                                                                                if (c1 >= ED_MAX_LINE - 1) c1 = ED_MAX_LINE - 2;
                                                                                                                                s1 = 0;
                                                                                                                                if (c2 < len2) {
                                                                                                                                    size_t rem = strlen(s2 + c2);
                                                                                                                                    size_t room = (ED_MAX_LINE - 1) - (size_t)c1;
                                                                                                                                    if (rem > room) rem = room;
                                                                                                                                    memcpy(s1 + c1, s2 + c2, rem);
                                                                                                                                    s1[c1 + (int)rem] = 0;
                                                                                                                                }
                                                                                                                                for (int i = l1 + 1; i <= l2; i++) {
                                                                                                                                    free(t->lines[i]);
                                                                                                                                    t->lines[i] = NULL;
                                                                                                                                }
                                                                                                                                int del = l2 - l1;
                                                                                                                                for (int i = l1 + 1; i + del < t->lineCount; i++) t->lines[i] = t->lines[i + del];
                                                                                                                                for (int i = t->lineCount - del; i < t->lineCount; i++) t->lines[i] = NULL;
                                                                                                                                t->lineCount -= del;
                                                                                                                            }
                                                                                                                            t->caretLine = l1;
                                                                                                                            t->caretCol = c1;
                                                                                                                            t->selActive = 0;
                                                                                                                            t->dirty = 1;
                                                                                                                            TouchEdit();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void InsertUtf8(const char *bytes, int n) {
                                                                                                                            if (!bytes || n <= 0) return;
                                                                                                                            if (CurBuf()->selActive) DeleteSel();
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            char *lp = Buf_AllocLine(t, t->caretLine);
                                                                                                                            if (!lp) return;
                                                                                                                            int len = (int)strlen(lp);
                                                                                                                            if (len + n >= ED_MAX_LINE - 1) return;
                                                                                                                            if (t->caretCol < 0) t->caretCol = 0;
                                                                                                                            if (t->caretCol > len) t->caretCol = len;
                                                                                                                            memmove(lp + t->caretCol + n, lp + t->caretCol, (size_t)(len - t->caretCol + 1));
                                                                                                                            memcpy(lp + t->caretCol, bytes, (size_t)n);
                                                                                                                            t->caretCol += n;
                                                                                                                            t->dirty = 1;
                                                                                                                            t->selActive = 0;
                                                                                                                            TouchEdit();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void InsertCharAscii(char ch) { InsertUtf8(&ch, 1); }
                                                                                                                        
                                                                                                                        static void InsertWideChar(wchar_t wc) {
                                                                                                                            if (wc == 0) return;
                                                                                                                            wchar_t in[2] = {wc, 0};
                                                                                                                            char u8[8];
                                                                                                                            int n = WideCharToMultiByte(CP_UTF8, 0, in, 1, u8, sizeof(u8), NULL, NULL);
                                                                                                                            if (n > 0) InsertUtf8(u8, n);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void Backspace(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (t->selActive) { DeleteSel(); return; }
                                                                                                                            char *lp = Buf_AllocLine(t, t->caretLine);
                                                                                                                            if (!lp) return;
                                                                                                                            if (t->caretCol > 0) {
                                                                                                                                int c = t->caretCol - 1;
                                                                                                                                while (c > 0 && ((unsigned char)lp[c] & 0xC0) == 0x80) c--;
                                                                                                                                int len = (int)strlen(lp);
                                                                                                                                memmove(lp + c, lp + t->caretCol, (size_t)(len - t->caretCol + 1));
                                                                                                                                t->caretCol = c;
                                                                                                                            } else if (t->caretLine > 0) {
                                                                                                                                char *prev = Buf_AllocLine(t, t->caretLine - 1);
                                                                                                                                int pl = (int)strlen(prev), cl = (int)strlen(lp);
                                                                                                                                if (pl + cl < ED_MAX_LINE - 1) {
                                                                                                                                    memcpy(prev + pl, lp, (size_t)cl + 1);
                                                                                                                                    free(t->lines[t->caretLine]);
                                                                                                                                    for (int i = t->caretLine; i < t->lineCount - 1; i++) t->lines[i] = t->lines[i + 1];
                                                                                                                                    t->lines[--t->lineCount] = NULL;
                                                                                                                                    t->caretLine--;
                                                                                                                                    t->caretCol = pl;
                                                                                                                                }
                                                                                                                            }
                                                                                                                            t->dirty = 1;
                                                                                                                            TouchEdit();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DeleteChar(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (t->selActive) { DeleteSel(); return; }
                                                                                                                            char *lp = Buf_AllocLine(t, t->caretLine);
                                                                                                                            if (!lp) return;
                                                                                                                            int len = (int)strlen(lp);
                                                                                                                            if (t->caretCol < len) {
                                                                                                                                int n = Utf8CharLen((unsigned char)lp[t->caretCol]);
                                                                                                                                if (t->caretCol + n > len) n = len - t->caretCol;
                                                                                                                                memmove(lp + t->caretCol, lp + t->caretCol + n, (size_t)(len - t->caretCol - n + 1));
                                                                                                                                t->dirty = 1;
                                                                                                                                TouchEdit();
                                                                                                                            } else if (t->caretLine + 1 < t->lineCount) {
                                                                                                                                char *nxt = Buf_AllocLine(t, t->caretLine + 1);
                                                                                                                                int nl = (int)strlen(nxt);
                                                                                                                                if (len + nl < ED_MAX_LINE - 1) {
                                                                                                                                    memcpy(lp + len, nxt, (size_t)nl + 1);
                                                                                                                                    free(t->lines[t->caretLine + 1]);
                                                                                                                                    for (int i = t->caretLine + 1; i < t->lineCount - 1; i++) t->lines[i] = t->lines[i + 1];
                                                                                                                                    t->lines[--t->lineCount] = NULL;
                                                                                                                                    t->dirty = 1;
                                                                                                                                    TouchEdit();
                                                                                                                                }
                                                                                                                            }
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void NewLine(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (t->selActive) DeleteSel();
                                                                                                                            char *lp = Buf_AllocLine(t, t->caretLine);
                                                                                                                            if (!lp) return;
                                                                                                                            int len = (int)strlen(lp);
                                                                                                                            if (t->caretCol > len) t->caretCol = len;
                                                                                                                            int ind = 0;
                                                                                                                            while (lp[ind] == ' ' && ind < 120) ind++;
                                                                                                                            if (!Buf_EnsureCap(t, t->lineCount + 1)) return;
                                                                                                                            for (int i = t->lineCount; i > t->caretLine + 1; i--) t->lines[i] = t->lines[i - 1];
                                                                                                                            t->lines[t->caretLine + 1] = NULL;
                                                                                                                            char *nxt = Buf_AllocLine(t, t->caretLine + 1);
                                                                                                                            if (!nxt) return;
                                                                                                                            memset(nxt, ' ', (size_t)ind);
                                                                                                                            size_t tailLen = strlen(lp + t->caretCol);
                                                                                                                            if ((size_t)ind + tailLen >= ED_MAX_LINE) tailLen = (ED_MAX_LINE - 1) - (size_t)ind;
                                                                                                                            memcpy(nxt + ind, lp + t->caretCol, tailLen);
                                                                                                                            nxt[ind + (int)tailLen] = 0;
                                                                                                                            lp[t->caretCol] = 0;
                                                                                                                            t->lineCount++;
                                                                                                                            t->caretLine++;
                                                                                                                            t->caretCol = ind;
                                                                                                                            t->dirty = 1;
                                                                                                                            TouchEdit();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void GetSelText(char *out, size_t cap) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            char *dst = out;
                                                                                                                            size_t left = cap ? cap - 1 : 0;
                                                                                                                            out[0] = 0;
                                                                                                                            if (!t->selActive) {
                                                                                                                                const char *ln = (t->caretLine < t->lineCount) ? t->lines[t->caretLine] : NULL;
                                                                                                                                if (ln) {
                                                                                                                                    size_t n = strlen(ln);
                                                                                                                                    if (n > left) n = left;
                                                                                                                                    memcpy(dst, ln, n);
                                                                                                                                    dst += n;
                                                                                                                                }
                                                                                                                                *dst = 0;
                                                                                                                                return;
                                                                                                                            }
                                                                                                                            int l1, c1, l2, c2;
                                                                                                                            NormSel(t, &l1, &c1, &l2, &c2);
                                                                                                                            for (int li = l1; li <= l2 && li < t->lineCount; li++) {
                                                                                                                                const char *line = t->lines[li];
                                                                                                                                if (!line) continue;
                                                                                                                                int llen = (int)strlen(line);
                                                                                                                                int st = (li == l1) ? c1 : 0;
                                                                                                                                int en = (li == l2) ? c2 : llen;
                                                                                                                                if (st > llen) st = llen;
                                                                                                                                if (en > llen) en = llen;
                                                                                                                                if (en > st) {
                                                                                                                                    size_t n = (size_t)(en - st);
                                                                                                                                    if (n > left) n = left;
                                                                                                                                    memcpy(dst, line + st, n);
                                                                                                                                    dst += n;
                                                                                                                                    left -= n;
                                                                                                                                }
                                                                                                                                if (li < l2 && left >= 2) {
                                                                                                                                    *dst++ = '\r';
                                                                                                                                    *dst++ = '\n';
                                                                                                                                    left -= 2;
                                                                                                                                }
                                                                                                                            }
                                                                                                                            *dst = 0;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void CopySel(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            size_t need = 0;
                                                                                                                            if (!t->selActive) {
                                                                                                                                need = (t->caretLine < t->lineCount && t->lines[t->caretLine]) ? strlen(t->lines[t->caretLine]) : 0;
                                                                                                                            } else {
                                                                                                                                int l1, c1, l2, c2;
                                                                                                                                NormSel(t, &l1, &c1, &l2, &c2);
                                                                                                                                for (int li = l1; li <= l2 && li < t->lineCount; li++) {
                                                                                                                                    const char *line = t->lines[li];
                                                                                                                                    if (!line) continue;
                                                                                                                                    int llen = (int)strlen(line);
                                                                                                                                    int st = (li == l1) ? c1 : 0;
                                                                                                                                    int en = (li == l2) ? c2 : llen;
                                                                                                                                    if (st > llen) st = llen;
                                                                                                                                    if (en > llen) en = llen;
                                                                                                                                    if (en > st) need += (size_t)(en - st);
                                                                                                                                    if (li < l2) need += 2;
                                                                                                                                }
                                                                                                                            }
                                                                                                                            char *buf = (char *)malloc(need + 1);
                                                                                                                            if (!buf) return;
                                                                                                                            GetSelText(buf, need + 1);
                                                                                                                            if (!OpenClipboard(E.hwnd)) { free(buf); return; }
                                                                                                                            EmptyClipboard();
                                                                                                                            wchar_t *wu = (wchar_t *)malloc((need + 1) * sizeof(wchar_t));
                                                                                                                            if (wu) {
                                                                                                                                int wn = MultiByteToWideChar(CP_UTF8, 0, buf, -1, wu, (int)need + 1);
                                                                                                                                if (wn > 0) {
                                                                                                                                    HGLOBAL hu = GlobalAlloc(GMEM_MOVEABLE, (size_t)wn * sizeof(wchar_t));
                                                                                                                                    if (hu) {
                                                                                                                                        wchar_t *pp = (wchar_t *)GlobalLock(hu);
                                                                                                                                        if (pp) { memcpy(pp, wu, (size_t)wn * sizeof(wchar_t)); GlobalUnlock(hu); }
                                                                                                                                        SetClipboardData(CF_UNICODETEXT, hu);
                                                                                                                                    }
                                                                                                                                }
                                                                                                                                free(wu);
                                                                                                                            }
                                                                                                                            HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, need + 1);
                                                                                                                            if (h) {
                                                                                                                                char *pp = (char *)GlobalLock(h);
                                                                                                                                if (pp) { memcpy(pp, buf, need + 1); GlobalUnlock(h); }
                                                                                                                                SetClipboardData(CF_TEXT, h);
                                                                                                                            }
                                                                                                                            CloseClipboard();
                                                                                                                            free(buf);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void InsertTextStream(const char *txt) {
                                                                                                                            if (!txt) return;
                                                                                                                            for (const char *p = txt; *p; p++) {
                                                                                                                                if (*p == '\r') continue;
                                                                                                                                if (*p == '\n') NewLine();
                                                                                                                                else {
                                                                                                                                    int n = Utf8CharLen((unsigned char)*p);
                                                                                                                                    if (n > 1) {
                                                                                                                                        if ((int)strlen(p) < n) n = 1;
                                                                                                                                        InsertUtf8(p, n);
                                                                                                                                        p += n - 1;
                                                                                                                                    } else {
                                                                                                                                        InsertCharAscii(*p);
                                                                                                                                    }
                                                                                                                                }
                                                                                                                            }
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void PasteClip(void) {
                                                                                                                            PushUndo();
                                                                                                                            if (CurBuf()->selActive) DeleteSel();
                                                                                                                            if (!OpenClipboard(E.hwnd)) return;
                                                                                                                            HANDLE hu = GetClipboardData(CF_UNICODETEXT);
                                                                                                                            if (hu) {
                                                                                                                                wchar_t *wt = (wchar_t *)GlobalLock(hu);
                                                                                                                                if (wt) {
                                                                                                                                    char *u8 = WideToUtf8Alloc(wt, -1);
                                                                                                                                    if (u8) { InsertTextStream(u8); free(u8); }
                                                                                                                                    GlobalUnlock(hu);
                                                                                                                                }
                                                                                                                                CloseClipboard();
                                                                                                                                EnsureCaretVisible();
                                                                                                                                UpdateStatus();
                                                                                                                                return;
                                                                                                                            }
                                                                                                                            HANDLE h = GetClipboardData(CF_TEXT);
                                                                                                                            if (h) {
                                                                                                                                char *txt = (char *)GlobalLock(h);
                                                                                                                                if (txt) { InsertTextStream(txt); GlobalUnlock(h); }
                                                                                                                            }
                                                                                                                            CloseClipboard();
                                                                                                                            EnsureCaretVisible();
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void CutSel(void) {
                                                                                                                            if (!CurBuf()->selActive) return;
                                                                                                                            CopySel();
                                                                                                                            PushUndo();
                                                                                                                            DeleteSel();
                                                                                                                            EnsureCaretVisible();
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void SelectAll(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (t->lineCount <= 0) return;
                                                                                                                            int last = t->lineCount - 1;
                                                                                                                            char *ln = Buf_AllocLine(t, last);
                                                                                                                            t->selActive = 1;
                                                                                                                            t->selL1 = 0; t->selC1 = 0;
                                                                                                                            t->selL2 = last; t->selC2 = ln ? (int)strlen(ln) : 0;
                                                                                                                            t->caretLine = t->selL2; t->caretCol = t->selC2;
                                                                                                                            EnsureCaretVisible();
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void MoveCaret(int dl, int dc, int extendSel) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (extendSel && !t->selActive) {
                                                                                                                                t->selActive = 1;
                                                                                                                                t->selL1 = t->caretLine;
                                                                                                                                t->selC1 = t->caretCol;
                                                                                                                            }
                                                                                                                            int nl = t->caretLine + dl;
                                                                                                                            if (nl < 0) nl = 0;
                                                                                                                            if (nl >= t->lineCount) nl = t->lineCount - 1;
                                                                                                                            t->caretLine = nl;
                                                                                                                            char *line = Buf_AllocLine(t, t->caretLine);
                                                                                                                            int len = line ? (int)strlen(line) : 0;
                                                                                                                            if (dc != 0) {
                                                                                                                                int nc = t->caretCol;
                                                                                                                                if (dc > 0) {
                                                                                                                                    for (int k = 0; k < dc && nc < len; k++) nc += Utf8CharLen((unsigned char)line[nc]);
                                                                                                                                } else {
                                                                                                                                    for (int k = 0; k < -dc && nc > 0; k--) {
                                                                                                                                        int c = nc - 1;
                                                                                                                                        while (c > 0 && ((unsigned char)line[c] & 0xC0) == 0x80) c--;
                                                                                                                                        nc = c;
                                                                                                                                    }
                                                                                                                                }
                                                                                                                                if (nc < 0) nc = 0;
                                                                                                                                if (nc > len) nc = len;
                                                                                                                                t->caretCol = nc;
                                                                                                                            } else if (t->caretCol > len) {
                                                                                                                                t->caretCol = len;
                                                                                                                            }
                                                                                                                            if (extendSel) {
                                                                                                                                t->selL2 = t->caretLine;
                                                                                                                                t->selC2 = t->caretCol;
                                                                                                                            } else {
                                                                                                                                t->selActive = 0;
                                                                                                                            }
                                                                                                                            EnsureCaretVisible();
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void CaretFromXY(int x, int y, int *outLine, int *outCol) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            int line = 0, col = 0;
                                                                                                                            HDC hdc = GetDC(E.hwnd);
                                                                                                                            HFONT of = hdc ? (HFONT)SelectObject(hdc, E.font) : NULL;
                                                                                                                            if (E.wrap) {
                                                                                                                                int targetRow = (y - ContentTop()) / (E.lineH > 0 ? E.lineH : 20);
                                                                                                                                if (targetRow < 0) targetRow = 0;
                                                                                                                                int acc = 0, seg = 0;
                                                                                                                                line = t->scrollY;
                                                                                                                                while (line < t->lineCount) {
                                                                                                                                    int sc = SegCountLine(line);
                                                                                                                                    if (targetRow < acc + sc) { seg = targetRow - acc; break; }
                                                                                                                                    acc += sc;
                                                                                                                                    line++;
                                                                                                                                }
                                                                                                                                if (line >= t->lineCount) {
                                                                                                                                    line = t->lineCount - 1;
                                                                                                                                    seg = SegCountLine(line) - 1;
                                                                                                                                    if (seg < 0) seg = 0;
                                                                                                                                }
                                                                                                                                int cpr = CharsPerRow();
                                                                                                                                int segStart = seg * cpr;
                                                                                                                                int targetX = x - ED_GUTTER_W;
                                                                                                                                if (targetX < 0) targetX = 0;
                                                                                                                                const char *ln = t->lines[line];
                                                                                                                                int len = ln ? (int)strlen(ln) : 0;
                                                                                                                                if (segStart > len) segStart = len;
                                                                                                                                int cx = 0;
                                                                                                                                col = segStart;
                                                                                                                                while (ln && ln[col] && (col - segStart) < cpr) {
                                                                                                                                    int bl = Utf8CharLen((unsigned char)ln[col]);
                                                                                                                                    if (col + bl > len) bl = len - col;
                                                                                                                                    int w2 = hdc ? PrefixW(hdc, ln + col, bl) : E.charW;
                                                                                                                                    if (w2 <= 0) w2 = E.charW;
                                                                                                                                    if (cx + w2 / 2 > targetX) break;
                                                                                                                                    cx += w2;
                                                                                                                                    col += bl;
                                                                                                                                }
                                                                                                                            } else {
                                                                                                                                line = t->scrollY + (y - ContentTop()) / (E.lineH > 0 ? E.lineH : 20);
                                                                                                                                if (line < 0) line = 0;
                                                                                                                                if (line >= t->lineCount) line = t->lineCount - 1;
                                                                                                                                const char *ln = t->lines[line];
                                                                                                                                int len = ln ? (int)strlen(ln) : 0;
                                                                                                                                int targetX = x - ED_GUTTER_W + t->scrollX;
                                                                                                                                if (targetX < 0) targetX = 0;
                                                                                                                                int cx = 0;
                                                                                                                                col = 0;
                                                                                                                                while (ln && ln[col]) {
                                                                                                                                    int bl = Utf8CharLen((unsigned char)ln[col]);
                                                                                                                                    if (col + bl > len) bl = len - col;
                                                                                                                                    int w2 = hdc ? PrefixW(hdc, ln + col, bl) : E.charW;
                                                                                                                                    if (w2 <= 0) w2 = E.charW;
                                                                                                                                    if (cx + w2 / 2 > targetX) break;
                                                                                                                                    cx += w2;
                                                                                                                                    col += bl;
                                                                                                                                }
                                                                                                                            }
                                                                                                                            if (hdc) { SelectObject(hdc, of); ReleaseDC(E.hwnd, hdc); }
                                                                                                                            *outLine = line;
                                                                                                                            *outCol = col;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int LangOfFile(void) {
                                                                                                                            const char *dot = strrchr(CurBuf()->file, '.');
                                                                                                                            if (!dot) return LANG_TXT;
                                                                                                                            const char *e = dot + 1;
                                                                                                                            if (_stricmp(e, "html") == 0 || _stricmp(e, "htm") == 0 || _stricmp(e, "xml") == 0) return LANG_HTML;
                                                                                                                            if (_stricmp(e, "css") == 0 || _stricmp(e, "scss") == 0) return LANG_CSS;
                                                                                                                            if (_stricmp(e, "js") == 0 || _stricmp(e, "mjs") == 0 || _stricmp(e, "ts") == 0 || _stricmp(e, "jsx") == 0 || _stricmp(e, "tsx") == 0) return LANG_JS;
                                                                                                                            if (_stricmp(e, "rs") == 0) return LANG_RUST;
                                                                                                                            if (_stricmp(e, "py") == 0 || _stricmp(e, "pyw") == 0) return LANG_PY;
                                                                                                                            if (_stricmp(e, "java") == 0) return LANG_JAVA;
                                                                                                                            if (_stricmp(e, "zig") == 0) return LANG_ZIG;
                                                                                                                            if (_stricmp(e, "c") == 0 || _stricmp(e, "h") == 0) return LANG_C;
                                                                                                                            if (_stricmp(e, "cpp") == 0 || _stricmp(e, "cxx") == 0 || _stricmp(e, "cc") == 0 || _stricmp(e, "hpp") == 0) return LANG_CPP;
                                                                                                                            return LANG_TXT;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int InList(const char *w, const char **list) {
                                                                                                                            for (int i = 0; list[i]; i++) if (strcmp(w, list[i]) == 0) return 1;
                                                                                                                            return 0;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int KwKind(int lang, const char *w) {
                                                                                                                            static const char *kwC[] = {"if","else","for","while","do","switch","case","default","break","continue","return","goto","sizeof",NULL};
                                                                                                                            static const char *tyC[] = {"int","char","void","float","double","long","short","unsigned","signed","struct","enum","union","typedef","const","static","volatile","extern","size_t",NULL};
                                                                                                                            static const char *kwCPP[] = {"if","else","for","while","do","switch","case","default","break","continue","return","goto","sizeof","class","public","private","protected","namespace","template","typename","virtual","friend","using","new","delete","this","try","catch","throw","operator","constexpr","noexcept","override","final",NULL};
                                                                                                                            static const char *tyCPP[] = {"int","char","void","float","double","long","short","unsigned","signed","struct","enum","union","typedef","const","static","volatile","extern","auto","bool","true","false","nullptr",NULL};
                                                                                                                            static const char *kwRust[] = {"fn","let","mut","if","else","for","while","loop","return","struct","enum","impl","pub","use","mod","const","static","break","continue","match","in","as","where","trait","type","unsafe","extern","crate","self","Self","super","ref","move","async","await","dyn",NULL};
                                                                                                                            static const char *tyRust[] = {"i8","i16","i32","i64","i128","isize","u8","u16","u32","u64","u128","usize","f32","f64","bool","char","str","String","Vec","Option","Result","Box","true","false",NULL};
                                                                                                                            static const char *kwJS[] = {"function","var","let","const","if","else","for","while","do","switch","case","default","break","continue","return","typeof","new","this","class","extends","import","from","export","try","catch","finally","throw","async","await","in","of","instanceof","void","delete","yield","super",NULL};
                                                                                                                            static const char *tyJS[] = {"true","false","null","undefined","NaN","Infinity",NULL};
                                                                                                                            static const char *propCSS[] = {"color","background","background-color","background-image","margin","margin-top","margin-bottom","margin-left","margin-right","padding","padding-top","padding-bottom","padding-left","padding-right","border","border-radius","border-top","border-bottom","display","flex","flex-direction","justify-content","align-items","align-content","gap","grid","grid-template-columns","width","height","min-width","max-width","min-height","max-height","font-size","font-family","font-weight","position","top","left","right","bottom","z-index","overflow","overflow-x","overflow-y","cursor","text-align","line-height","letter-spacing","box-shadow","transition","transform","opacity","visibility","outline","list-style","white-space","vertical-align","float","clear","content","box-sizing",NULL};
                                                                                                                            static const char *valCSS[] = {"red","green","blue","white","black","yellow","orange","purple","pink","gray","grey","transparent","none","block","inline","inline-block","flex","grid","relative","absolute","fixed","sticky","static","solid","dashed","dotted","center","left","right","auto","bold","normal","italic","hidden","visible","scroll","cover","contain","pointer","row","column","wrap","nowrap","space-between","space-around","uppercase","lowercase","capitalize","underline",NULL};
                                                                                                                            static const char *kwPy[] = {"def","class","if","elif","else","for","while","return","import","from","as","pass","break","continue","try","except","finally","raise","with","lambda","and","or","not","in","is","global","nonlocal","assert","del","yield","async","await","match","case",NULL};
                                                                                                                            static const char *tyPy[] = {"True","False","None","int","float","str","bool","list","dict","set","tuple","bytes","object","print","len","range","type","self","cls",NULL};
                                                                                                                            static const char *kwJava[] = {"if","else","for","while","do","switch","case","default","break","continue","return","class","interface","enum","extends","implements","public","private","protected","static","final","abstract","new","this","super","try","catch","finally","throw","throws","import","package","void","instanceof","synchronized","volatile","transient","native","strictfp","goto","const",NULL};
                                                                                                                            static const char *tyJava[] = {"int","long","short","byte","char","float","double","boolean","String","Object","List","ArrayList","Map","HashMap","Set","void","true","false","null","var",NULL};
                                                                                                                            static const char *kwZig[] = {"fn","const","var","if","else","for","while","return","struct","enum","union","pub","usingnamespace","try","catch","defer","errdefer","switch","and","or","break","continue","test","comptime","inline","asm","unreachable","null","undefined","true","false","anytype","anyframe","async","await","suspend","resume","export",NULL};
                                                                                                                            static const char *tyZig[] = {"i8","i16","i32","i64","i128","isize","u8","u16","u32","u64","u128","usize","f16","f32","f64","f128","bool","void","type","anyerror","c_int","c_char","c_void",NULL};
                                                                                                                            if (lang == LANG_C) { if (InList(w, kwC)) return 1; if (InList(w, tyC)) return 2; }
                                                                                                                            else if (lang == LANG_CPP) { if (InList(w, kwCPP)) return 1; if (InList(w, tyCPP)) return 2; }
                                                                                                                            else if (lang == LANG_RUST) { if (InList(w, kwRust)) return 1; if (InList(w, tyRust)) return 2; }
                                                                                                                            else if (lang == LANG_JS) { if (InList(w, kwJS)) return 1; if (InList(w, tyJS)) return 2; }
                                                                                                                            else if (lang == LANG_CSS) { if (InList(w, propCSS)) return 1; if (InList(w, valCSS)) return 2; }
                                                                                                                            else if (lang == LANG_PY) { if (InList(w, kwPy)) return 1; if (InList(w, tyPy)) return 2; }
                                                                                                                            else if (lang == LANG_JAVA) { if (InList(w, kwJava)) return 1; if (InList(w, tyJava)) return 2; }
                                                                                                                            else if (lang == LANG_ZIG) { if (InList(w, kwZig)) return 1; if (InList(w, tyZig)) return 2; }
                                                                                                                            return 0;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void RecomputeCmt(Buf *b) {
                                                                                                                            int inBlock = 0;
                                                                                                                            int lang = LangOfFile();
                                                                                                                            for (int li = 0; li < b->lineCount; li++) {
                                                                                                                                if (b->cmt) b->cmt[li] = inBlock ? 1 : 0;
                                                                                                                                const char *s = b->lines[li];
                                                                                                                                if (!s) continue;
                                                                                                                                int i = 0, inStr = 0;
                                                                                                                                char q = 0;
                                                                                                                                while (s[i]) {
                                                                                                                                    char c = s[i], nx = s[i + 1];
                                                                                                                                    if (lang == LANG_HTML) {
                                                                                                                                        if (!inBlock && c == '<' && nx == '!' && s[i + 2] == '-' && s[i + 3] == '-') { inBlock = 1; i += 4; continue; }
                                                                                                                                        if (inBlock && c == '-' && nx == '-' && s[i + 2] == '>') { inBlock = 0; i += 3; continue; }
                                                                                                                                        i++; continue;
                                                                                                                                    }
                                                                                                                                    if (inBlock) {
                                                                                                                                        if (c == '*' && nx == '/') { inBlock = 0; i += 2; continue; }
                                                                                                                                        i++; continue;
                                                                                                                                    }
                                                                                                                                    if (inStr) {
                                                                                                                                        if (c == '\\' && nx) { i += 2; continue; }
                                                                                                                                        if (c == q) inStr = 0;
                                                                                                                                        i++; continue;
                                                                                                                                    }
                                                                                                                                    if (lang == LANG_PY) {
                                                                                                                                        if (c == '#') break;
                                                                                                                                        if (c == '"' && nx == '"' && s[i + 2] == '"') { i += 3; while (s[i] && !(s[i] == '"' && s[i + 1] == '"' && s[i + 2] == '"')) i++; if (s[i]) i += 3; continue; }
                                                                                                                                        if (c == '\'' && nx == '\'' && s[i + 2] == '\'') { i += 3; while (s[i] && !(s[i] == '\'' && s[i + 1] == '\'' && s[i + 2] == '\'')) i++; if (s[i]) i += 3; continue; }
                                                                                                                                    }
                                                                                                                                    if (c == '/' && nx == '/' && lang != LANG_PY && lang != LANG_CSS) break;
                                                                                                                                    if (c == '/' && nx == '*' && lang != LANG_PY) { inBlock = 1; i += 2; continue; }
                                                                                                                                    if (c == '"' || c == '\'') { inStr = 1; q = c; i++; continue; }
                                                                                                                                    i++;
                                                                                                                                }
                                                                                                                            }
                                                                                                                            E.synDirty = 0;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static COLORREF C_Bg(void) { return E.dark ? RGB(30, 30, 30) : RGB(255, 255, 255); }
                                                                                                                        static COLORREF C_Fg(void) { return E.dark ? RGB(212, 212, 212) : RGB(30, 30, 30); }
                                                                                                                        static COLORREF C_TabBar(void) { return E.dark ? RGB(37, 37, 38) : RGB(230, 230, 230); }
                                                                                                                        static COLORREF C_Tab(void) { return E.dark ? RGB(45, 45, 46) : RGB(220, 220, 220); }
                                                                                                                        static COLORREF C_TabActive(void) { return E.dark ? RGB(30, 30, 30) : RGB(255, 255, 255); }
                                                                                                                        static COLORREF C_Gutter(void) { return E.dark ? RGB(25, 25, 25) : RGB(245, 245, 245); }
                                                                                                                        static COLORREF C_Accent(void) { return RGB(0, 122, 204); }
                                                                                                                        
                                                                                                                        #define COL_KW    (E.dark ? RGB(86, 156, 214)  : RGB(0, 0, 200))
                                                                                                                        #define COL_TYPE  (E.dark ? RGB(78, 201, 176)  : RGB(0, 128, 128))
                                                                                                                        #define COL_STR   (E.dark ? RGB(206, 145, 120) : RGB(163, 21, 21))
                                                                                                                        #define COL_NUM   (E.dark ? RGB(181, 206, 168) : RGB(9, 136, 90))
                                                                                                                        #define COL_CMT   (E.dark ? RGB(106, 153, 85)  : RGB(0, 128, 0))
                                                                                                                        #define COL_PRE   (E.dark ? RGB(197, 134, 192) : RGB(128, 0, 128))
                                                                                                                        #define COL_FN    (E.dark ? RGB(220, 220, 170) : RGB(121, 94, 38))
                                                                                                                        #define COL_PUNCT (E.dark ? RGB(255, 215, 0)   : RGB(150, 110, 0))
                                                                                                                        
                                                                                                                        static void FillSolid(HDC hdc, int l, int t, int r, int b, COLORREF col) {
                                                                                                                            if (r <= l || b <= t) return;
                                                                                                                            HBRUSH br = CreateSolidBrush(col);
                                                                                                                            RECT rc = {l, t, r, b};
                                                                                                                            FillRect(hdc, &rc, br);
                                                                                                                            DeleteObject(br);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DrawUtf8(HDC hdc, int x, int y, const char *s, int n) {
                                                                                                                            if (!s || n <= 0) return;
                                                                                                                            if (n >= ED_MAX_LINE) n = ED_MAX_LINE - 1;
                                                                                                                            char tmp[ED_MAX_LINE];
                                                                                                                            memcpy(tmp, s, (size_t)n);
                                                                                                                            tmp[n] = 0;
                                                                                                                            wchar_t w[ED_MAX_LINE];
                                                                                                                            int wn = Utf8ToWide(tmp, w, ED_MAX_LINE);
                                                                                                                            if (wn > 0) TextOutW(hdc, x, y, w, wn);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DrawTok(HDC hdc, int x, int y, const char *s, int st, int n, COLORREF col) {
                                                                                                                            if (n <= 0) return;
                                                                                                                            SetTextColor(hdc, col);
                                                                                                                            DrawUtf8(hdc, x, y, s + st, n);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DrawSelBg(HDC hdc, int li, int y, const char *s) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (!t->selActive) return;
                                                                                                                            int len = (int)strlen(s);
                                                                                                                            int l1, c1, l2, c2;
                                                                                                                            NormSel(t, &l1, &c1, &l2, &c2);
                                                                                                                            if (li < l1 || li > l2) return;
                                                                                                                            int st = (li == l1) ? c1 : 0;
                                                                                                                            int en = (li == l2) ? c2 : len;
                                                                                                                            if (en <= st) return;
                                                                                                                            int x1 = CaretX(hdc, s, st);
                                                                                                                            int x2 = CaretX(hdc, s, en);
                                                                                                                            FillSolid(hdc, x1, y, x2, y + E.lineH, RGB(38, 79, 120));
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DrawLine(HDC hdc, int li, int y) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            char *s = Buf_AllocLine(t, li);
                                                                                                                            if (!s) return;
                                                                                                                            char wrapBuf[ED_MAX_LINE];
                                                                                                                            if (E.wrap) {
                                                                                                                                int cpr = CharsPerRow();
                                                                                                                                if ((int)strlen(s) > cpr) {
                                                                                                                                    memcpy(wrapBuf, s, (size_t)cpr);
                                                                                                                                    wrapBuf[cpr] = 0;
                                                                                                                                    s = wrapBuf;
                                                                                                                                }
                                                                                                                            }
                                                                                                                            int len = (int)strlen(s);
                                                                                                                            int xOff = E.wrap ? 0 : t->scrollX;
                                                                                                                            if (li == t->caretLine) FillSolid(hdc, ED_GUTTER_W, y, 10000, y + E.lineH, E.dark ? RGB(45, 45, 55) : RGB(235, 242, 255));
                                                                                                                            else if (li == E.hoverLine) FillSolid(hdc, ED_GUTTER_W, y, 10000, y + E.lineH, E.dark ? RGB(40, 40, 48) : RGB(248, 248, 240));
                                                                                                                            DrawSelBg(hdc, li, y, s);
                                                                                                                            int lvl = 0;
                                                                                                                            for (char *q = s; *q == ' '; q++) lvl++;
                                                                                                                            int levels = lvl / 4;
                                                                                                                            if (levels > 0) {
                                                                                                                                HPEN pen = CreatePen(PS_SOLID, 1, E.dark ? RGB(70, 70, 80) : RGB(215, 215, 215));
                                                                                                                                HPEN old = (HPEN)SelectObject(hdc, pen);
                                                                                                                                for (int g = 1; g <= levels; g++) {
                                                                                                                                    int gx = ED_GUTTER_W - xOff + (g - 1) * 4 * E.charW + E.charW / 2;
                                                                                                                                    MoveToEx(hdc, gx, y, NULL);
                                                                                                                                    LineTo(hdc, gx, y + E.lineH);
                                                                                                                                }
                                                                                                                                SelectObject(hdc, old);
                                                                                                                                DeleteObject(pen);
                                                                                                                            }
                                                                                                                            int matchPos = -1;
                                                                                                                            if (li == t->caretLine && t->caretCol > 0 && t->caretCol <= len) {
                                                                                                                                char c = s[t->caretCol - 1];
                                                                                                                                char open = 0, close = 0;
                                                                                                                                if (c == '(') { open = '('; close = ')'; }
                                                                                                                                else if (c == ')') { open = ')'; close = '('; }
                                                                                                                                else if (c == '{') { open = '{'; close = '}'; }
                                                                                                                                else if (c == '}') { open = '}'; close = '{'; }
                                                                                                                                else if (c == '[') { open = '['; close = ']'; }
                                                                                                                                else if (c == ']') { open = ']'; close = '['; }
                                                                                                                                if (open) {
                                                                                                                                    int depth = 0;
                                                                                                                                    if (open == '(' || open == '{' || open == '[') {
                                                                                                                                        for (int i = t->caretCol - 1; i < len; i++) {
                                                                                                                                            if (s[i] == open) depth++;
                                                                                                                                            else if (s[i] == close && --depth == 0) { matchPos = i; break; }
                                                                                                                                        }
                                                                                                                                    } else {
                                                                                                                                        for (int i = t->caretCol - 1; i >= 0; i--) {
                                                                                                                                            if (s[i] == open) depth++;
                                                                                                                                            else if (s[i] == close && --depth == 0) { matchPos = i; break; }
                                                                                                                                        }
                                                                                                                                    }
                                                                                                                                }
                                                                                                                            }
                                                                                                                            if (matchPos >= 0) {
                                                                                                                                int mx = ED_GUTTER_W - xOff + PrefixW(hdc, s, matchPos);
                                                                                                                                FillSolid(hdc, mx, y + 1, mx + E.charW, y + E.lineH - 1, RGB(90, 90, 30));
                                                                                                                            }
                                                                                                                            int lang = LangOfFile();
                                                                                                                            if (lang == LANG_TXT) {
                                                                                                                                SetTextColor(hdc, C_Fg());
                                                                                                                                DrawUtf8(hdc, ED_GUTTER_W - xOff, y + 2, s, len);
                                                                                                                                return;
                                                                                                                            }
                                                                                                                            int i = 0;
                                                                                                                            int inBlock = (t->cmt && li < t->lineCap && t->cmt[li]) ? 1 : 0;
                                                                                                                            while (i < len) {
                                                                                                                                int px = ED_GUTTER_W - xOff + PrefixW(hdc, s, i);
                                                                                                                                if (lang == LANG_HTML) {
                                                                                                                                    if (inBlock) {
                                                                                                                                        int st = i;
                                                                                                                                        while (i < len && !(s[i] == '-' && s[i + 1] == '-' && s[i + 2] == '>')) i++;
                                                                                                                                        if (i < len) { i += 3; inBlock = 0; }
                                                                                                                                        DrawTok(hdc, px, y + 2, s, st, i - st, COL_CMT);
                                                                                                                                        continue;
                                                                                                                                    }
                                                                                                                                    if (s[i] == '<' && s[i + 1] == '!' && s[i + 2] == '-' && s[i + 3] == '-') {
                                                                                                                                        int st = i; i += 4; inBlock = 1;
                                                                                                                                        while (i < len && !(s[i] == '-' && s[i + 1] == '-' && s[i + 2] == '>')) i++;
                                                                                                                                        if (i < len) { i += 3; inBlock = 0; }
                                                                                                                                        DrawTok(hdc, px, y + 2, s, st, i - st, COL_CMT);
                                                                                                                                        continue;
                                                                                                                                    }
                                                                                                                                    if (s[i] == '<') {
                                                                                                                                        int st = i;
                                                                                                                                        while (i < len && s[i] != '>') i++;
                                                                                                                                        if (i < len) i++;
                                                                                                                                        DrawTok(hdc, px, y + 2, s, st, i - st, COL_KW);
                                                                                                                                        continue;
                                                                                                                                    }
                                                                                                                                }
                                                                                                                                if (inBlock) {
                                                                                                                                    int st = i;
                                                                                                                                    while (i < len && !(s[i] == '*' && s[i + 1] == '/')) i++;
                                                                                                                                    if (i < len) { i += 2; inBlock = 0; }
                                                                                                                                    DrawTok(hdc, px, y + 2, s, st, i - st, COL_CMT);
                                                                                                                                    continue;
                                                                                                                                }
                                                                                                                                if (lang == LANG_PY) {
                                                                                                                                    if (s[i] == '#') { DrawTok(hdc, px, y + 2, s, i, len - i, COL_CMT); break; }
                                                                                                                                    if (s[i] == '"' && i + 2 < len && s[i + 1] == '"' && s[i + 2] == '"') { int st = i; i += 3; while (i < len && !(s[i] == '"' && i + 2 < len && s[i + 1] == '"' && s[i + 2] == '"')) i++; if (i < len) i += 3; DrawTok(hdc, px, y + 2, s, st, i - st, COL_STR); continue; }
                                                                                                                                    if (s[i] == '\'' && i + 2 < len && s[i + 1] == '\'' && s[i + 2] == '\'') { int st = i; i += 3; while (i < len && !(s[i] == '\'' && i + 2 < len && s[i + 1] == '\'' && s[i + 2] == '\'')) i++; if (i < len) i += 3; DrawTok(hdc, px, y + 2, s, st, i - st, COL_STR); continue; }
                                                                                                                                    if (s[i] == '@') { int st = i++; while (i < len && (isalnum((unsigned char)s[i]) || s[i] == '_')) i++; DrawTok(hdc, px, y + 2, s, st, i - st, COL_FN); continue; }
                                                                                                                                }
                                                                                                                                if (lang == LANG_CSS && (s[i] == '.' || s[i] == '#')) { int st = i++; while (i < len && (isalnum((unsigned char)s[i]) || s[i] == '_' || s[i] == '-')) i++; DrawTok(hdc, px, y + 2, s, st, i - st, COL_FN); continue; }
                                                                                                                                if (lang == LANG_ZIG && s[i] == '@') { int st = i++; while (i < len && (isalnum((unsigned char)s[i]) || s[i] == '_')) i++; DrawTok(hdc, px, y + 2, s, st, i - st, COL_KW); continue; }
                                                                                                                                if (s[i] == '/' && s[i + 1] == '/' && lang != LANG_PY && lang != LANG_CSS) {
                                                                                                                                    DrawTok(hdc, px, y + 2, s, i, len - i, COL_CMT);
                                                                                                                                    break;
                                                                                                                                }
                                                                                                                                if (s[i] == '/' && s[i + 1] == '*' && lang != LANG_PY) {
                                                                                                                                    int st = i; i += 2; inBlock = 1;
                                                                                                                                    while (i < len && !(s[i] == '*' && s[i + 1] == '/')) i++;
                                                                                                                                    if (i < len) { i += 2; inBlock = 0; }
                                                                                                                                    DrawTok(hdc, px, y + 2, s, st, i - st, COL_CMT);
                                                                                                                                    continue;
                                                                                                                                }
                                                                                                                                if (s[i] == '#' && (lang == LANG_C || lang == LANG_CPP)) {
                                                                                                                                    DrawTok(hdc, px, y + 2, s, i, len - i, COL_PRE);
                                                                                                                                    break;
                                                                                                                                }
                                                                                                                                if (s[i] == '"' || s[i] == '\'') {
                                                                                                                                    char q = s[i];
                                                                                                                                    int st = i++;
                                                                                                                                    while (i < len) {
                                                                                                                                        if (s[i] == '\\' && i + 1 < len) { i += 2; continue; }
                                                                                                                                        if (s[i] == q) { i++; break; }
                                                                                                                                        i++;
                                                                                                                                    }
                                                                                                                                    DrawTok(hdc, px, y + 2, s, st, i - st, COL_STR);
                                                                                                                                    continue;
                                                                                                                                }
                                                                                                                                if (isdigit((unsigned char)s[i])) {
                                                                                                                                    int st = i;
                                                                                                                                    while (i < len && (isalnum((unsigned char)s[i]) || s[i] == '.')) i++;
                                                                                                                                    DrawTok(hdc, px, y + 2, s, st, i - st, COL_NUM);
                                                                                                                                    continue;
                                                                                                                                }
                                                                                                                                if (isalpha((unsigned char)s[i]) || s[i] == '_') {
                                                                                                                                    int st = i;
                                                                                                                                    while (i < len && (isalnum((unsigned char)s[i]) || s[i] == '_' || (lang == LANG_CSS && s[i] == '-'))) i++;
                                                                                                                                    char word[128];
                                                                                                                                    int wl = i - st;
                                                                                                                                    if (wl > 127) wl = 127;
                                                                                                                                    memcpy(word, s + st, (size_t)wl);
                                                                                                                                    word[wl] = 0;
                                                                                                                                    int kk = KwKind(lang, word);
                                                                                                                                    COLORREF col = C_Fg();
                                                                                                                                    if (kk == 1) col = COL_KW;
                                                                                                                                    else if (kk == 2) col = COL_TYPE;
                                                                                                                                    else if (s[i] == '(') col = COL_FN;
                                                                                                                                    DrawTok(hdc, px, y + 2, s, st, i - st, col);
                                                                                                                                    continue;
                                                                                                                                }
                                                                                                                                int bl = Utf8CharLen((unsigned char)s[i]);
                                                                                                                                if (i + bl > len) bl = len - i;
                                                                                                                                COLORREF pcol = (strchr("(){}[]", s[i]) != NULL) ? COL_PUNCT : C_Fg();
                                                                                                                                DrawTok(hdc, px, y + 2, s, i, bl, pcol);
                                                                                                                                i += bl;
                                                                                                                            }
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DrawLineSeg(HDC hdc, int li, int y, int seg) {
                                                                                                                            if (seg == 0) { DrawLine(hdc, li, y); return; }
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            const char *s = t->lines[li];
                                                                                                                            if (!s) return;
                                                                                                                            int cpr = CharsPerRow();
                                                                                                                            int st = seg * cpr;
                                                                                                                            int len = (int)strlen(s);
                                                                                                                            if (st >= len) return;
                                                                                                                            int en = st + cpr;
                                                                                                                            if (en > len) en = len;
                                                                                                                            if (t->selActive) {
                                                                                                                                int l1, c1, l2, c2;
                                                                                                                                NormSel(t, &l1, &c1, &l2, &c2);
                                                                                                                                if (li >= l1 && li <= l2) {
                                                                                                                                    int sst = (li == l1) ? c1 : 0;
                                                                                                                                    int een = (li == l2) ? c2 : len;
                                                                                                                                    if (sst < st) sst = st;
                                                                                                                                    if (een > en) een = en;
                                                                                                                                    if (een > sst) {
                                                                                                                                        int x1 = ED_GUTTER_W + PrefixW(hdc, s + st, sst - st);
                                                                                                                                        int x2 = ED_GUTTER_W + PrefixW(hdc, s + st, een - st);
                                                                                                                                        FillSolid(hdc, x1, y, x2, y + E.lineH, RGB(38, 79, 120));
                                                                                                                                    }
                                                                                                                                }
                                                                                                                            }
                                                                                                                            /* Wrap continuation: arrow in the empty gutter = same logical line, not a new line. */
                                                                                                                            SetTextColor(hdc, E.dark ? RGB(120, 180, 255) : RGB(30, 90, 180));
                                                                                                                            DrawUtf8(hdc, ED_GUTTER_W - 28, y + 2, "->", 2);
                                                                                                                            { /* Colored continuation, same rules as DrawLine, limited to [st,en). */
                                                                                                                                int lang = LangOfFile();
                                                                                                                                if (lang == LANG_TXT) { SetTextColor(hdc, C_Fg()); DrawUtf8(hdc, ED_GUTTER_W, y + 2, s + st, en - st); }
                                                                                                                                else {
                                                                                                                                    int inBlock = (t->cmt && li < t->lineCap && t->cmt[li]) ? 1 : 0;
                                                                                                                                    int inStr = 0; char strQ = 0;
                                                                                                                                    for (int pi = 0; pi < st;) {
                                                                                                                                        if (lang == LANG_PY) {
                                                                                                                                            if (s[pi] == '#') { inStr = -1; break; }
                                                                                                                                            if (s[pi] == '"' && pi + 2 < st && s[pi + 1] == '"' && s[pi + 2] == '"') { pi += 3; while (pi < st && !(s[pi] == '"' && pi + 2 < st && s[pi + 1] == '"' && s[pi + 2] == '"')) pi++; if (pi < st) pi += 3; continue; }
                                                                                                                                            if (s[pi] == '\'' && pi + 2 < st && s[pi + 1] == '\'' && s[pi + 2] == '\'') { pi += 3; while (pi < st && !(s[pi] == '\'' && pi + 2 < st && s[pi + 1] == '\'' && s[pi + 2] == '\'')) pi++; if (pi < st) pi += 3; continue; }
                                                                                                                                        }
                                                                                                                                        if (inBlock) { if (s[pi] == '*' && pi + 1 < st && s[pi + 1] == '/') { inBlock = 0; pi += 2; } else pi++; continue; }
                                                                                                                                        if (inStr) { if (s[pi] == '\\' && pi + 1 < st) pi += 2; else if (s[pi] == strQ) { inStr = 0; pi++; } else pi++; continue; }
                                                                                                                                        if (s[pi] == '/' && pi + 1 < st && s[pi + 1] == '/' && lang != LANG_PY && lang != LANG_CSS) { inStr = -1; break; }
                                                                                                                                        if (s[pi] == '/' && pi + 1 < st && s[pi + 1] == '*' && lang != LANG_PY) { inBlock = 1; pi += 2; continue; }
                                                                                                                                        if (s[pi] == '"' || s[pi] == '\'') { inStr = 1; strQ = s[pi]; pi++; continue; }
                                                                                                                                        pi++;
                                                                                                                                    }
                                                                                                                                    int i = st;
                                                                                                                                    if (inStr == -1) { DrawTok(hdc, ED_GUTTER_W, y + 2, s, st, en - st, COL_CMT); i = en; }
                                                                                                                                    else if (inBlock) { int bs = i; while (i < en && !(s[i] == '*' && i + 1 < en && s[i + 1] == '/')) i++; if (i < en) i += 2; DrawTok(hdc, ED_GUTTER_W, y + 2, s, bs, i - bs, COL_CMT); }
                                                                                                                                    else if (inStr) { int bs = i; while (i < en) { if (s[i] == '\\' && i + 1 < en) { i += 2; continue; } if (s[i] == strQ) { i++; break; } i++; } DrawTok(hdc, ED_GUTTER_W, y + 2, s, bs, i - bs, COL_STR); }
                                                                                                                                    while (i < en) {
                                                                                                                                        int px = ED_GUTTER_W + PrefixW(hdc, s + st, i - st);
                                                                                                                                        if (lang == LANG_PY) {
                                                                                                                                            if (s[i] == '#') { DrawTok(hdc, px, y + 2, s, i, en - i, COL_CMT); break; }
                                                                                                                                            if (s[i] == '"' && i + 2 < en && s[i + 1] == '"' && s[i + 2] == '"') { int bs = i; i += 3; while (i < en && !(s[i] == '"' && i + 2 < en && s[i + 1] == '"' && s[i + 2] == '"')) i++; if (i < en) i += 3; DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_STR); continue; }
                                                                                                                                            if (s[i] == '\'' && i + 2 < en && s[i + 1] == '\'' && s[i + 2] == '\'') { int bs = i; i += 3; while (i < en && !(s[i] == '\'' && i + 2 < en && s[i + 1] == '\'' && s[i + 2] == '\'')) i++; if (i < en) i += 3; DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_STR); continue; }
                                                                                                                                            if (s[i] == '@') { int bs = i++; while (i < en && (isalnum((unsigned char)s[i]) || s[i] == '_')) i++; DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_FN); continue; }
                                                                                                                                        }
                                                                                                                                        if (lang == LANG_CSS && (s[i] == '.' || s[i] == '#')) { int bs = i++; while (i < en && (isalnum((unsigned char)s[i]) || s[i] == '_' || s[i] == '-')) i++; DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_FN); continue; }
                                                                                                                                        if (lang == LANG_ZIG && s[i] == '@') { int bs = i++; while (i < en && (isalnum((unsigned char)s[i]) || s[i] == '_')) i++; DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_KW); continue; }
                                                                                                                                        if (inBlock) { int bs = i; while (i < en && !(s[i] == '*' && i + 1 < en && s[i + 1] == '/')) i++; if (i < en) i += 2; DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_CMT); inBlock = 0; continue; }
                                                                                                                                        if (s[i] == '/' && i + 1 < en && s[i + 1] == '/' && lang != LANG_PY && lang != LANG_CSS) { DrawTok(hdc, px, y + 2, s, i, en - i, COL_CMT); break; }
                                                                                                                                        if (s[i] == '/' && i + 1 < en && s[i + 1] == '*' && lang != LANG_PY) { int bs = i; i += 2; inBlock = 1; while (i < en && !(s[i] == '*' && i + 1 < en && s[i + 1] == '/')) i++; if (i < en) { i += 2; inBlock = 0; } DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_CMT); continue; }
                                                                                                                                        if (lang == LANG_HTML && s[i] == '<') { int bs = i; while (i < en && s[i] != '>') i++; if (i < en) i++; DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_KW); continue; }
                                                                                                                                        if (s[i] == '#' && (lang == LANG_C || lang == LANG_CPP)) { DrawTok(hdc, px, y + 2, s, i, en - i, COL_PRE); break; }
                                                                                                                                        if (s[i] == '"' || s[i] == '\'') { char q = s[i]; int bs = i++; while (i < en) { if (s[i] == '\\' && i + 1 < en) { i += 2; continue; } if (s[i] == q) { i++; break; } i++; } DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_STR); continue; }
                                                                                                                                        if (isdigit((unsigned char)s[i])) { int bs = i; while (i < en && (isalnum((unsigned char)s[i]) || s[i] == '.')) i++; DrawTok(hdc, px, y + 2, s, bs, i - bs, COL_NUM); continue; }
                                                                                                                                        if (isalpha((unsigned char)s[i]) || s[i] == '_') { int bs = i; while (i < en && (isalnum((unsigned char)s[i]) || s[i] == '_' || (lang == LANG_CSS && s[i] == '-'))) i++; char word[128]; int wl = i - bs; if (wl > 127) wl = 127; memcpy(word, s + bs, (size_t)wl); word[wl] = 0; int kk = KwKind(lang, word); COLORREF col = C_Fg(); if (kk == 1) col = COL_KW; else if (kk == 2) col = COL_TYPE; else if (i < en && s[i] == '(') col = COL_FN; DrawTok(hdc, px, y + 2, s, bs, i - bs, col); continue; }
                                                                                                                                        int bl = Utf8CharLen((unsigned char)s[i]); if (i + bl > en) bl = en - i; COLORREF pcol = (strchr("(){}[]", s[i]) != NULL) ? COL_PUNCT : C_Fg(); DrawTok(hdc, px, y + 2, s, i, bl, pcol); i += bl;
                                                                                                                                    }
                                                                                                                                }
                                                                                                                            }
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int HexVal(int c) {
                                                                                                                            if (c >= '0' && c <= '9') return c - '0';
                                                                                                                            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                                                                                                                            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                                                                                                                            return -1;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void HexEnsureVisible(void) {
                                                                                                                            int row = E.hexOff / 16;
                                                                                                                            int vis = VisibleLines();
                                                                                                                            if (row < CurBuf()->scrollY) CurBuf()->scrollY = row;
                                                                                                                            if (row >= CurBuf()->scrollY + vis) CurBuf()->scrollY = row - vis + 1;
                                                                                                                            ClampScroll();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void HexEditNibble(int v) {
                                                                                                                            char *all = Buf_Join(CurBuf());
                                                                                                                            if (!all) return;
                                                                                                                            size_t total = strlen(all);
                                                                                                                            if (E.hexOff < 0 || (size_t)E.hexOff >= total) { free(all); return; }
                                                                                                                            unsigned char old = (unsigned char)all[E.hexOff];
                                                                                                                            unsigned char nw = (E.hexNibble == 0)
                                                                                                                            ? (unsigned char)((v << 4) | (old & 0x0F))
                                                                                                                            : (unsigned char)((old & 0xF0) | v);
                                                                                                                            if (nw == 0) { free(all); return; }
                                                                                                                            if (E.hexNibble == 0) PushUndo();
                                                                                                                            all[E.hexOff] = (char)nw;
                                                                                                                            int saveScroll = CurBuf()->scrollY;
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            Buf_Split(t, all);
                                                                                                                            free(all);
                                                                                                                            t->dirty = 1;
                                                                                                                            t->scrollY = saveScroll;
                                                                                                                            if (E.hexNibble == 1) {
                                                                                                                                E.hexNibble = 0;
                                                                                                                                if ((size_t)(E.hexOff + 1) < total) E.hexOff++;
                                                                                                                            } else {
                                                                                                                                E.hexNibble = 1;
                                                                                                                            }
                                                                                                                            HexEnsureVisible();
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DrawHexLineCached(HDC hdc, const char *all, size_t total, int hexRow, int y) {
                                                                                                                            size_t off = (size_t)hexRow * 16;
                                                                                                                            if (off >= total && hexRow != 0) return;
                                                                                                                            char line[160];
                                                                                                                            int pos = snprintf(line, sizeof(line), "%08X  ", (unsigned int)off);
                                                                                                                            for (int b = 0; b < 16; b++) {
                                                                                                                                if (off + (size_t)b < total)
                                                                                                                                pos += snprintf(line + pos, sizeof(line) - (size_t)pos, "%02X ", (unsigned char)all[off + (size_t)b]);
                                                                                                                                else
                                                                                                                                pos += snprintf(line + pos, sizeof(line) - (size_t)pos, "   ");
                                                                                                                                if (b == 7) pos += snprintf(line + pos, sizeof(line) - (size_t)pos, " ");
                                                                                                                            }
                                                                                                                            pos += snprintf(line + pos, sizeof(line) - (size_t)pos, " |");
                                                                                                                            for (int b = 0; b < 16; b++) {
                                                                                                                                if (off + (size_t)b < total) {
                                                                                                                                    unsigned char c = (unsigned char)all[off + (size_t)b];
                                                                                                                                    line[pos++] = (c >= 32 && c < 127) ? (char)c : '.';
                                                                                                                                } else {
                                                                                                                                    line[pos++] = ' ';
                                                                                                                                }
                                                                                                                            }
                                                                                                                            line[pos++] = '|';
                                                                                                                            line[pos] = 0;
                                                                                                                            if ((size_t)(hexRow * 16) <= (size_t)E.hexOff && E.hexOff < hexRow * 16 + 16) {
                                                                                                                                int col = E.hexOff - hexRow * 16;
                                                                                                                                int start = (col < 8) ? 10 + col * 3 : 11 + col * 3;
                                                                                                                                int bx = ED_GUTTER_W + 4 + start * E.charW;
                                                                                                                                FillSolid(hdc, bx, y, bx + 2 * E.charW, y + E.lineH, C_Accent());
                                                                                                                            }
                                                                                                                            SetTextColor(hdc, E.dark ? RGB(156, 220, 254) : RGB(0, 100, 180));
                                                                                                                            DrawUtf8(hdc, ED_GUTTER_W + 4, y + 2, line, pos);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DrawGutterNumbers(HDC hdc, int top, int bottom) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            FillSolid(hdc, 0, top, ED_GUTTER_W, bottom, C_Gutter());
                                                                                                                            HPEN sep = CreatePen(PS_SOLID, 1, E.dark ? RGB(60, 60, 60) : RGB(200, 200, 200));
                                                                                                                            HPEN oldPen = (HPEN)SelectObject(hdc, sep);
                                                                                                                            MoveToEx(hdc, ED_GUTTER_W - 1, top, NULL);
                                                                                                                            LineTo(hdc, ED_GUTTER_W - 1, bottom);
                                                                                                                            SelectObject(hdc, oldPen);
                                                                                                                            DeleteObject(sep);
                                                                                                                            SetBkMode(hdc, TRANSPARENT);
                                                                                                                            SelectObject(hdc, E.font);
                                                                                                                            int vy = top;
                                                                                                                            int li = t->scrollY;
                                                                                                                            while (li < t->lineCount && vy < bottom) {
                                                                                                                                int sc = SegCountLine(li);
                                                                                                                                if (li == t->caretLine)
                                                                                                                                FillSolid(hdc, 0, vy, ED_GUTTER_W - 1, vy + E.lineH, E.dark ? RGB(50, 50, 60) : RGB(225, 235, 250));
                                                                                                                                char num[32];
                                                                                                                                int nl = snprintf(num, sizeof(num), "%d", li + 1);
                                                                                                                                SetTextColor(hdc, (li == t->caretLine) ? (E.dark ? RGB(220, 220, 220) : RGB(20, 20, 20))
                                                                                                                                : (E.dark ? RGB(130, 130, 130) : RGB(140, 140, 140)));
                                                                                                                                DrawUtf8(hdc, ED_GUTTER_W - 6 - nl * E.charW, vy + 2, num, nl);
                                                                                                                                vy += sc * E.lineH;
                                                                                                                                li++;
                                                                                                                            }
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void DoPaint(HWND hwnd) {
                                                                                                                            PAINTSTRUCT ps;
                                                                                                                            HDC orig = BeginPaint(hwnd, &ps);
                                                                                                                            RECT rc;
                                                                                                                            GetClientRect(hwnd, &rc);
                                                                                                                            int W = rc.right > 0 ? rc.right : 1;
                                                                                                                            int H = rc.bottom > 0 ? rc.bottom : 1;
                                                                                                                            HDC hdc = CreateCompatibleDC(orig);
                                                                                                                            HBITMAP bmp = CreateCompatibleBitmap(orig, W, H);
                                                                                                                            HBITMAP oldBmp = (HBITMAP)SelectObject(hdc, bmp);
                                                                                                                            int cTop = ContentTop();
                                                                                                                            int cBot = ContentBottom();
                                                                                                                            int hsTop = HScrollTop();
                                                                                                                            int bTop = BottomBarTop();
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (E.synDirty && !E.hexMode) RecomputeCmt(t);
                                                                                                                            FillSolid(hdc, 0, 0, W, H, C_Bg());
                                                                                                                            SelectObject(hdc, E.fontSmall);
                                                                                                                            SetBkMode(hdc, TRANSPARENT);
                                                                                                                            FillSolid(hdc, 0, 0, W, ED_HEADER_H, E.dark ? RGB(22, 22, 24) : RGB(235, 235, 235));
                                                                                                                            SetTextColor(hdc, C_Fg());
                                                                                                                            DrawUtf8(hdc, 10, 5, "MiEit-Pro", 9);
                                                                                                                            {
                                                                                                                                const char *hb[] = {"-", "[]", "X"};
                                                                                                                                for (int i = 0; i < 3; i++) {
                                                                                                                                    int bx = W - 108 + i * 36;
                                                                                                                                    int hov = (E.hoverHdr == 300 + i);
                                                                                                                                    COLORREF bg = hov ? (i == 2 ? RGB(220, 60, 60) : C_Accent()) : (E.dark ? RGB(22, 22, 24) : RGB(235, 235, 235));
                                                                                                                                    FillSolid(hdc, bx, 0, bx + 36, ED_HEADER_H, bg);
                                                                                                                                    SetTextColor(hdc, hov ? RGB(255, 255, 255) : C_Fg());
                                                                                                                                    DrawUtf8(hdc, bx + 13, 5, hb[i], (int)strlen(hb[i]));
                                                                                                                                }
                                                                                                                            }
                                                                                                                            FillSolid(hdc, 0, ED_HEADER_H, W, cTop, C_TabBar());
                                                                                                                            for (int i = 0; i < E.tabCount; i++) {
                                                                                                                                int tx = 4 + i * 160;
                                                                                                                                int active = (i == E.curTab);
                                                                                                                                COLORREF tbg = active ? C_TabActive() : (E.hoverTab == i ? C_Accent() : C_Tab());
                                                                                                                                FillSolid(hdc, tx, ED_HEADER_H + 2, tx + 158, cTop - 1, tbg);
                                                                                                                                if (active) FillSolid(hdc, tx, ED_HEADER_H + 2, tx + 158, ED_HEADER_H + 4, C_Accent());
                                                                                                                                Buf *bt = &E.tabs[i];
                                                                                                                                const char *name = "Untitled";
                                                                                                                                if (bt->file[0]) {
                                                                                                                                    const char *bs = strrchr(bt->file, '\\');
                                                                                                                                    if (!bs) bs = strrchr(bt->file, '/');
                                                                                                                                    name = bs ? bs + 1 : bt->file;
                                                                                                                                }
                                                                                                                                char label[32];
                                                                                                                                snprintf(label, sizeof(label), "%.13s%s", name, bt->dirty ? "*" : "");
                                                                                                                                SetTextColor(hdc, (active || E.hoverTab == i) ? (E.dark || E.hoverTab == i ? RGB(255, 255, 255) : C_Fg()) : C_Fg());
                                                                                                                                DrawUtf8(hdc, tx + 8, ED_HEADER_H + 6, label, (int)strlen(label));
                                                                                                                                if (E.tabCount > 1) {
                                                                                                                                    int cx = tx + 138;
                                                                                                                                    if (E.hoverClose == i) FillSolid(hdc, cx, ED_HEADER_H + 5, cx + 16, ED_HEADER_H + 22, RGB(210, 60, 60));
                                                                                                                                    SetTextColor(hdc, E.hoverClose == i ? RGB(255, 255, 255) : RGB(150, 150, 150));
                                                                                                                                    DrawUtf8(hdc, cx + 4, ED_HEADER_H + 5, "x", 1);
                                                                                                                                }
                                                                                                                            }
                                                                                                                            if (E.tabCount < ED_MAX_TABS) {
                                                                                                                                int px = 4 + E.tabCount * 160;
                                                                                                                                FillSolid(hdc, px, ED_HEADER_H + 4, px + 26, cTop - 3, E.hoverTab == 200 ? C_Accent() : C_Tab());
                                                                                                                                SetTextColor(hdc, C_Fg());
                                                                                                                                DrawUtf8(hdc, px + 9, ED_HEADER_H + 5, "+", 1);
                                                                                                                            }
                                                                                                                            SelectObject(hdc, E.font);
                                                                                                                            if (E.hexMode) {
                                                                                                                                FillSolid(hdc, 0, cTop, ED_GUTTER_W, cBot, C_Gutter());
                                                                                                                                char *all = Buf_Join(t);
                                                                                                                                size_t tot = all ? strlen(all) : 0;
                                                                                                                                int totalRows = tot ? (int)((tot + 15) / 16) : 1;
                                                                                                                                ClampScrollWithTotal(totalRows);
                                                                                                                                int vy = cTop;
                                                                                                                                int row = t->scrollY;
                                                                                                                                while (row < totalRows && vy < cBot) {
                                                                                                                                    if (all) DrawHexLineCached(hdc, all, tot, row, vy);
                                                                                                                                    vy += E.lineH;
                                                                                                                                    row++;
                                                                                                                                }
                                                                                                                                free(all);
                                                                                                                            } else {
                                                                                                                                DrawGutterNumbers(hdc, cTop, cBot);
                                                                                                                                int vy = cTop;
                                                                                                                                int li = t->scrollY;
                                                                                                                                while (li < t->lineCount && vy < cBot) {
                                                                                                                                    int sc = SegCountLine(li);
                                                                                                                                    for (int seg = 0; seg < sc && vy < cBot; seg++) {
                                                                                                                                        DrawLineSeg(hdc, li, vy, seg);
                                                                                                                                        vy += E.lineH;
                                                                                                                                    }
                                                                                                                                    li++;
                                                                                                                                }
                                                                                                                                if (t->caretLine >= t->scrollY && t->caretLine < t->lineCount) {
                                                                                                                                    int cy = cTop;
                                                                                                                                    for (int i = t->scrollY; i < t->caretLine; i++) cy += SegCountLine(i) * E.lineH;
                                                                                                                                    if (E.wrap) {
                                                                                                                                        int cpr = CharsPerRow();
                                                                                                                                        cy += (t->caretCol / cpr) * E.lineH;
                                                                                                                                    }
                                                                                                                                    if (cy >= cTop && cy < cBot) {
                                                                                                                                        const char *cl = t->lines[t->caretLine] ? t->lines[t->caretLine] : "";
                                                                                                                                        int cx = CaretX(hdc, cl, t->caretCol);
                                                                                                                                        if (cx >= ED_GUTTER_W && cx < W - ED_SCROLL_W)
                                                                                                                                        FillSolid(hdc, cx, cy + 2, cx + 2, cy + E.lineH - 2, E.dark ? RGB(255, 255, 255) : RGB(0, 0, 0));
                                                                                                                                    }
                                                                                                                                }
                                                                                                                            }
                                                                                                                            FillSolid(hdc, W - ED_SCROLL_W, cTop, W, cBot, E.dark ? RGB(38, 38, 38) : RGB(232, 232, 232));
                                                                                                                            {
                                                                                                                                int totalLines = t->lineCount > 0 ? t->lineCount : 1;
                                                                                                                                int vis = VisibleLines();
                                                                                                                                int trackH = cBot - cTop;
                                                                                                                                if (trackH > 0) {
                                                                                                                                    int thumbH = (totalLines > vis) ? (trackH * vis) / totalLines : trackH;
                                                                                                                                    if (thumbH < 24) thumbH = 24;
                                                                                                                                    if (thumbH > trackH) thumbH = trackH;
                                                                                                                                    int maxS = totalLines - vis;
                                                                                                                                    int thumbY = cTop + (maxS > 0 ? ((trackH - thumbH) * t->scrollY) / maxS : 0);
                                                                                                                                    FillSolid(hdc, W - ED_SCROLL_W + 2, thumbY, W - 2, thumbY + thumbH, E.dark ? RGB(95, 95, 100) : RGB(170, 170, 175));
                                                                                                                                }
                                                                                                                            }
                                                                                                                            FillSolid(hdc, 0, hsTop, W, bTop, E.dark ? RGB(34, 34, 36) : RGB(236, 236, 236));
                                                                                                                            {
                                                                                                                                int maxX = MaxScrollX();
                                                                                                                                int trackX = ED_GUTTER_W, trackW = W - ED_SCROLL_W - ED_GUTTER_W;
                                                                                                                                if (trackW > 20) {
                                                                                                                                    int thumbW = (maxX > 0) ? (trackW * trackW) / (trackW + maxX) : trackW;
                                                                                                                                    if (thumbW < 30) thumbW = 30;
                                                                                                                                    if (thumbW > trackW) thumbW = trackW;
                                                                                                                                    int thumbX = trackX + (maxX > 0 ? ((trackW - thumbW) * t->scrollX) / maxX : 0);
                                                                                                                                    FillSolid(hdc, thumbX, hsTop + 3, thumbX + thumbW, bTop - 3, E.dark ? RGB(90, 90, 95) : RGB(175, 175, 180));
                                                                                                                                }
                                                                                                                            }
                                                                                                                            SelectObject(hdc, E.fontSmall);
                                                                                                                            FillSolid(hdc, 0, bTop, W, H - ED_STATUS_H, E.dark ? RGB(37, 37, 38) : RGB(232, 232, 232));
                                                                                                                            {
                                                                                                                                const char *btns[] = {"New", "Open", "Save", "Tools", NULL};
                                                                                                                                for (int i = 0; i < 5; i++) {
                                                                                                                                    int bx = 8 + i * 84;
                                                                                                                                    const char *lbl = btns[i]; char wrapLbl[24]; if (i == 4) { snprintf(wrapLbl, sizeof(wrapLbl), "Wrap %s ->", E.wrap ? "ON" : "OFF"); lbl = wrapLbl; }
                                                                                                                                    FillSolid(hdc, bx, bTop + 6, bx + 76, bTop + ED_BOTTOM_H - 6, E.hoverBtn == i ? C_Accent() : C_Tab());
                                                                                                                                    SetTextColor(hdc, E.hoverBtn == i ? RGB(255, 255, 255) : C_Fg());
                                                                                                                                    DrawUtf8(hdc, i == 4 ? bx + 4 : bx + 20, bTop + 10, lbl, (int)strlen(lbl));
                                                                                                                                }
                                                                                                                            }
                                                                                                                            FillSolid(hdc, 0, H - ED_STATUS_H, W, H, C_Accent());
                                                                                                                            SetTextColor(hdc, RGB(255, 255, 255));
                                                                                                                            DrawUtf8(hdc, 4, H - ED_STATUS_H + 2, E.status, (int)strlen(E.status));
                                                                                                                            BitBlt(orig, 0, 0, W, H, hdc, 0, 0, SRCCOPY);
                                                                                                                            SelectObject(hdc, oldBmp);
                                                                                                                            DeleteObject(bmp);
                                                                                                                            DeleteDC(hdc);
                                                                                                                            EndPaint(hwnd, &ps);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static const char *EncName(int e) {
                                                                                                                            if (e == 1) return "Arabic 1256";
                                                                                                                            if (e == 2) return "Western 1252";
                                                                                                                            if (e == 3) return "UTF-16 LE";
                                                                                                                            return "UTF-8";
                                                                                                                        }
                                                                                                                        static int EncCP(int e) {
                                                                                                                            if (e == 1) return 1256;
                                                                                                                            if (e == 2) return 1252;
                                                                                                                            return CP_UTF8;
                                                                                                                        }
                                                                                                                        static char *ReadFileEncoded(const char *pathA, int enc) {
                                                                                                                            wchar_t wp[MAX_PATH];
                                                                                                                            MultiByteToWideChar(CP_UTF8, 0, pathA, -1, wp, MAX_PATH);
                                                                                                                            FILE *f = _wfopen(wp, L"rb");
                                                                                                                            if (!f) return NULL;
                                                                                                                            if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
                                                                                                                            long sz = ftell(f);
                                                                                                                            if (sz < 0) { fclose(f); return NULL; }
                                                                                                                            rewind(f);
                                                                                                                            char *raw = (char *)malloc((size_t)sz + 4);
                                                                                                                            if (!raw) { fclose(f); return NULL; }
                                                                                                                            size_t rd = fread(raw, 1, (size_t)sz, f);
                                                                                                                            fclose(f);
                                                                                                                            raw[rd] = 0;
                                                                                                                            if (enc == 3) {
                                                                                                                                if (rd >= 2 && (unsigned char)raw[0] == 0xFF && (unsigned char)raw[1] == 0xFE) {
                                                                                                                                    char *u = WideToUtf8Alloc((wchar_t *)(raw + 2), (int)((rd - 2) / 2));
                                                                                                                                    free(raw);
                                                                                                                                    return u;
                                                                                                                                }
                                                                                                                                if (rd >= 2 && (unsigned char)raw[0] == 0xFE && (unsigned char)raw[1] == 0xFF) {
                                                                                                                                    int wl = (int)((rd - 2) / 2);
                                                                                                                                    wchar_t *w = (wchar_t *)malloc(((size_t)wl + 1) * sizeof(wchar_t));
                                                                                                                                    if (!w) { free(raw); return NULL; }
                                                                                                                                    for (int i = 0; i < wl; i++)
                                                                                                                                    w[i] = (wchar_t)(((unsigned char)raw[2 + i * 2] << 8) | (unsigned char)raw[2 + i * 2 + 1]);
                                                                                                                                    w[wl] = 0;
                                                                                                                                    char *u = WideToUtf8Alloc(w, wl);
                                                                                                                                    free(w); free(raw);
                                                                                                                                    return u;
                                                                                                                                }
                                                                                                                                char *u = WideToUtf8Alloc((wchar_t *)raw, (int)(rd / 2));
                                                                                                                                free(raw);
                                                                                                                                return u;
                                                                                                                            }
                                                                                                                            char *pp = raw;
                                                                                                                            if (rd >= 3 && (unsigned char)pp[0] == 0xEF && (unsigned char)pp[1] == 0xBB && (unsigned char)pp[2] == 0xBF) pp += 3;
                                                                                                                            if (enc == 1 || enc == 2) {
                                                                                                                                int cp = EncCP(enc);
                                                                                                                                int need = MultiByteToWideChar(cp, 0, pp, -1, NULL, 0);
                                                                                                                                wchar_t *w = (wchar_t *)calloc((size_t)(need > 0 ? need : 1) + 1, sizeof(wchar_t));
                                                                                                                                if (w && need > 0) MultiByteToWideChar(cp, 0, pp, -1, w, need);
                                                                                                                                char *u = WideToUtf8Alloc(w, -1);
                                                                                                                                free(w); free(raw);
                                                                                                                                return u;
                                                                                                                            }
                                                                                                                            int valid = 1;
                                                                                                                            for (char *q = pp; *q;) {
                                                                                                                                unsigned char c = (unsigned char)*q;
                                                                                                                                int need = 1;
                                                                                                                                if (c < 0x80) need = 1;
                                                                                                                                else if ((c & 0xE0) == 0xC0) need = 2;
                                                                                                                                else if ((c & 0xF0) == 0xE0) need = 3;
                                                                                                                                else if ((c & 0xF8) == 0xF0) need = 4;
                                                                                                                                else { valid = 0; break; }
                                                                                                                                for (int k = 1; k < need; k++) {
                                                                                                                                    if ((unsigned char)q[k] == 0 || ((unsigned char)q[k] & 0xC0) != 0x80) { valid = 0; break; }
                                                                                                                                }
                                                                                                                                if (!valid) break;
                                                                                                                                q += need;
                                                                                                                            }
                                                                                                                            if (valid) {
                                                                                                                                if (pp != raw) memmove(raw, pp, strlen(pp) + 1);
                                                                                                                                return raw;
                                                                                                                            }
                                                                                                                            int need = MultiByteToWideChar(1256, 0, pp, -1, NULL, 0);
                                                                                                                            wchar_t *out = (wchar_t *)calloc((size_t)(need > 0 ? need : 1) + 1, sizeof(wchar_t));
                                                                                                                            if (out && need > 0) MultiByteToWideChar(1256, 0, pp, -1, out, need);
                                                                                                                            char *u = WideToUtf8Alloc(out, -1);
                                                                                                                            free(out); free(raw);
                                                                                                                            return u;
                                                                                                                        }
                                                                                                                        static int WriteFileEncoded(const char *pathA, const char *txt, int enc) {
                                                                                                                            wchar_t wp[MAX_PATH];
                                                                                                                            MultiByteToWideChar(CP_UTF8, 0, pathA, -1, wp, MAX_PATH);
                                                                                                                            FILE *f = _wfopen(wp, L"wb");
                                                                                                                            if (!f) return 0;
                                                                                                                            if (enc == 3) {
                                                                                                                                unsigned char bom[2] = {0xFF, 0xFE};
                                                                                                                                fwrite(bom, 1, 2, f);
                                                                                                                                int need = MultiByteToWideChar(CP_UTF8, 0, txt, -1, NULL, 0);
                                                                                                                                wchar_t *w = (wchar_t *)calloc((size_t)(need > 0 ? need : 1) + 1, sizeof(wchar_t));
                                                                                                                                if (w && need > 0) {
                                                                                                                                    MultiByteToWideChar(CP_UTF8, 0, txt, -1, w, need);
                                                                                                                                    fwrite(w, sizeof(wchar_t), wcslen(w), f);
                                                                                                                                }
                                                                                                                                free(w);
                                                                                                                                fclose(f);
                                                                                                                                return 1;
                                                                                                                            }
                                                                                                                            if (enc == 1 || enc == 2) {
                                                                                                                                int cp = EncCP(enc);
                                                                                                                                int need = MultiByteToWideChar(CP_UTF8, 0, txt, -1, NULL, 0);
                                                                                                                                wchar_t *w = (wchar_t *)calloc((size_t)(need > 0 ? need : 1) + 1, sizeof(wchar_t));
                                                                                                                                if (w && need > 0) MultiByteToWideChar(CP_UTF8, 0, txt, -1, w, need);
                                                                                                                                int na = WideCharToMultiByte(cp, 0, w, -1, NULL, 0, NULL, NULL);
                                                                                                                                char *a = (char *)calloc((size_t)(na > 0 ? na : 1) + 1, 1);
                                                                                                                                if (a && na > 0) {
                                                                                                                                    WideCharToMultiByte(cp, 0, w, -1, a, na, NULL, NULL);
                                                                                                                                    fwrite(a, 1, strlen(a), f);
                                                                                                                                }
                                                                                                                                free(w); free(a);
                                                                                                                                fclose(f);
                                                                                                                                return 1;
                                                                                                                            }
                                                                                                                            fwrite(txt, 1, strlen(txt), f);
                                                                                                                            fclose(f);
                                                                                                                            return 1;
                                                                                                                        }
                                                                                                                        static void ReloadWithEncoding(int enc) {
                                                                                                                            E.encoding = enc;
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (!t->file[0]) { UpdateStatus(); return; }
                                                                                                                            if (t->dirty && MessageBoxA(E.hwnd, "Unsaved changes will be lost. Continue?", "Reload", MB_YESNO) == IDNO) return;
                                                                                                                            char *u8 = ReadFileEncoded(t->file, enc);
                                                                                                                            if (!u8) { MessageBoxA(E.hwnd, "Could not read file.", "Encoding", MB_OK); return; }
                                                                                                                            PushUndo();
                                                                                                                            Buf_Split(t, u8);
                                                                                                                            free(u8);
                                                                                                                            t->dirty = 0;
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        static int DoSaveTab(Buf *b) {
                                                                                                                            if (!b->file[0]) return 0;
                                                                                                                            char *all = Buf_Join(b);
                                                                                                                            if (!all) return 0;
                                                                                                                            int ok = WriteFileEncoded(b->file, all, E.encoding);
                                                                                                                            free(all);
                                                                                                                            if (ok) { b->dirty = 0; UpdateStatus(); }
                                                                                                                            return ok;
                                                                                                                        }
                                                                                                                        static void DoSaveAs(void) {
                                                                                                                            OPENFILENAMEW ofn = {0};
                                                                                                                            wchar_t fileW[MAX_PATH] = {0};
                                                                                                                            ofn.lStructSize = sizeof(ofn);
                                                                                                                            ofn.hwndOwner = E.hwnd;
                                                                                                                            ofn.lpstrFile = fileW;
                                                                                                                            ofn.nMaxFile = MAX_PATH;
                                                                                                                            ofn.lpstrFilter = L"Text Files\0*.txt\0Code Files\0*.c;*.h;*.cpp;*.rs;*.py;*.js;*.html;*.css\0All Files\0*.*\0";
                                                                                                                            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
                                                                                                                            if (GetSaveFileNameW(&ofn)) {
                                                                                                                                Buf *t = CurBuf();
                                                                                                                                char *u8 = WideToUtf8Alloc(fileW, -1);
                                                                                                                                if (u8) { strncpy(t->file, u8, MAX_PATH - 1); t->file[MAX_PATH - 1] = 0; free(u8); }
                                                                                                                                DoSaveTab(t);
                                                                                                                            }
                                                                                                                        }
                                                                                                                        static void DoOpen(void) {
                                                                                                                            OPENFILENAMEW ofn = {0};
                                                                                                                            wchar_t fileW[MAX_PATH] = {0};
                                                                                                                            ofn.lStructSize = sizeof(ofn);
                                                                                                                            ofn.hwndOwner = E.hwnd;
                                                                                                                            ofn.lpstrFile = fileW;
                                                                                                                            ofn.nMaxFile = MAX_PATH;
                                                                                                                            ofn.lpstrFilter = L"Code Files\0*.c;*.h;*.cpp;*.rs;*.py;*.js;*.html;*.css;*.txt;*.md\0All Files\0*.*\0";
                                                                                                                            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
                                                                                                                            if (!GetOpenFileNameW(&ofn)) return;
                                                                                                                            char *file = WideToUtf8Alloc(fileW, -1);
                                                                                                                            if (!file) return;
                                                                                                                            char *u8 = ReadFileEncoded(file, E.encoding);
                                                                                                                            if (!u8) { MessageBoxA(E.hwnd, "Could not read this file.", "Open", MB_OK); free(file); return; }
                                                                                                                            Buf *cur = CurBuf();
                                                                                                                            int empty = (cur->file[0] == 0 && !cur->dirty && (!cur->lines[0] || cur->lines[0][0] == 0) && cur->lineCount <= 1);
                                                                                                                            if (!empty) {
                                                                                                                                if (E.tabCount >= ED_MAX_TABS) {
                                                                                                                                    MessageBoxA(E.hwnd, "Too many tabs. Close one first.", "Tabs", MB_OK);
                                                                                                                                    free(u8);
                                                                                                                                    free(file);
                                                                                                                                    return;
                                                                                                                                }
                                                                                                                                E.curTab = E.tabCount++;
                                                                                                                                Buf_Init(&E.tabs[E.curTab]);
                                                                                                                            }
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            Buf_Split(t, u8);
                                                                                                                            free(u8);
                                                                                                                            strncpy(t->file, file, MAX_PATH - 1);
                                                                                                                            t->file[MAX_PATH - 1] = 0;
                                                                                                                            free(file);
                                                                                                                            t->dirty = 0;
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        /* --- Find & Replace --- */
                                                                                                                        static void DoFind(void) {
                                                                                                                            if (!E.findText[0]) return;
                                                                                                                            HWND parent = E.findDlg ? E.findDlg : E.hwnd;
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            char *all = Buf_Join(t);
                                                                                                                            if (!all) return;
                                                                                                                            size_t fl = strlen(E.findText);
                                                                                                                            E.findTotal = 0;
                                                                                                                            for (char *p = all; (p = strstr(p, E.findText)) != NULL; p += fl) E.findTotal++;
                                                                                                                            if (E.findTotal == 0) {
                                                                                                                                MessageBoxA(parent, "Not found", "Find", MB_OK | MB_APPLMODAL);
                                                                                                                                free(all);
                                                                                                                                E.findCur = 0;
                                                                                                                                UpdateStatus();
                                                                                                                                return;
                                                                                                                            }
                                                                                                                            size_t offset = 0;
                                                                                                                            for (int i = 0; i < t->caretLine && i < t->lineCount; i++)
                                                                                                                            offset += (t->lines[i] ? strlen(t->lines[i]) : 0) + 1;
                                                                                                                            offset += (size_t)(t->selActive ? t->selC2 : t->caretCol);
                                                                                                                            size_t allLen = strlen(all);
                                                                                                                            if (offset > allLen) offset = allLen;
                                                                                                                            char *found = strstr(all + offset, E.findText);
                                                                                                                            if (!found) found = strstr(all, E.findText);
                                                                                                                            int pos = (int)(found - all);
                                                                                                                            int line = 0, col = pos;
                                                                                                                            for (int i = 0; i < t->lineCount; i++) {
                                                                                                                                int l = (t->lines[i] ? (int)strlen(t->lines[i]) : 0) + 1;
                                                                                                                                if (col < l) { line = i; break; }
                                                                                                                                col -= l;
                                                                                                                            }
                                                                                                                            t->caretLine = line; t->caretCol = col; t->selActive = 1;
                                                                                                                            t->selL1 = line; t->selC1 = col; t->selL2 = line; t->selC2 = col + (int)fl;
                                                                                                                            E.findCur = 0;
                                                                                                                            for (char *p = all; p <= found; p++) if (strncmp(p, E.findText, fl) == 0) E.findCur++;
                                                                                                                            if (E.findCur == 0) E.findCur = 1;
                                                                                                                            free(all);
                                                                                                                            EnsureCaretVisible();
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        static void DoReplaceOne(void) {
                                                                                                                            if (!E.findText[0]) return;
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (t->selActive && t->selL1 == t->selL2) {
                                                                                                                                int len = t->selC2 - t->selC1;
                                                                                                                                if (len == (int)strlen(E.findText) && t->selL1 < t->lineCount) {
                                                                                                                                    const char *line = t->lines[t->selL1];
                                                                                                                                    if (line && strncmp(line + t->selC1, E.findText, (size_t)len) == 0) {
                                                                                                                                        PushUndo();
                                                                                                                                        DeleteSel();
                                                                                                                                        InsertUtf8(E.replaceText, (int)strlen(E.replaceText));
                                                                                                                                        t->dirty = 1;
                                                                                                                                        TouchEdit();
                                                                                                                                        UpdateStatus();
                                                                                                                                        DoFind();
                                                                                                                                        return;
                                                                                                                                    }
                                                                                                                                }
                                                                                                                            }
                                                                                                                            DoFind();
                                                                                                                        }
                                                                                                                        static void DoReplaceAll(void) {
                                                                                                                            if (!E.findText[0]) return;
                                                                                                                            HWND parent = E.findDlg ? E.findDlg : E.hwnd;
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            char *all = Buf_Join(t);
                                                                                                                            if (!all) return;
                                                                                                                            size_t fl = strlen(E.findText), rl = strlen(E.replaceText);
                                                                                                                            int count = 0;
                                                                                                                            for (char *pp = all; (pp = strstr(pp, E.findText)) != NULL; pp += fl) count++;
                                                                                                                            if (count == 0) { MessageBoxA(parent, "Not found", "Replace", MB_OK | MB_APPLMODAL); free(all); return; }
                                                                                                                            PushUndo();
                                                                                                                            size_t newLen = strlen(all) + (size_t)count * (rl > fl ? rl - fl : 0) + 16;
                                                                                                                            char *out = (char *)malloc(newLen);
                                                                                                                            if (!out) { free(all); return; }
                                                                                                                            char *w = out, *src = all, *f;
                                                                                                                            while ((f = strstr(src, E.findText)) != NULL) {
                                                                                                                                size_t n = (size_t)(f - src);
                                                                                                                                memcpy(w, src, n); w += n;
                                                                                                                                memcpy(w, E.replaceText, rl); w += rl;
                                                                                                                                src = f + fl;
                                                                                                                            }
                                                                                                                            strcpy(w, src);
                                                                                                                            Buf_Split(t, out);
                                                                                                                            free(out); free(all);
                                                                                                                            t->dirty = 1;
                                                                                                                            TouchEdit();
                                                                                                                            char msg[128];
                                                                                                                            snprintf(msg, sizeof(msg), "Replaced %d occurrence(s).", count);
                                                                                                                            MessageBoxA(parent, msg, "Replace All", MB_OK | MB_APPLMODAL);
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        /* --- Custom Context Menu for Find Edit Boxes - No Win32 Default --- */
                                                                                                                        static WNDPROC OldFindEditProc = NULL;
                                                                                                                        static WNDPROC OldReplaceEditProc = NULL;
                                                                                                                        
                                                                                                                        static void ShowEditOnlyMenu(HWND hEdit, int x, int y) {
                                                                                                                            HMENU m = CreatePopupMenu();
                                                                                                                            AppendMenuA(m, MF_STRING, 501, "Copy\tCtrl+C");
                                                                                                                            AppendMenuA(m, MF_STRING, 502, "Cut\tCtrl+X");
                                                                                                                            AppendMenuA(m, MF_STRING, 503, "Paste\tCtrl+V");
                                                                                                                            AppendMenuA(m, MF_SEPARATOR, 0, NULL);
                                                                                                                            AppendMenuA(m, MF_STRING, 504, "Select All\tCtrl+A");
                                                                                                                            int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_RIGHTBUTTON, x, y, 0, hEdit, NULL);
                                                                                                                            DestroyMenu(m);
                                                                                                                            if (cmd == 501) SendMessage(hEdit, WM_COPY, 0, 0);
                                                                                                                            else if (cmd == 502) SendMessage(hEdit, WM_CUT, 0, 0);
                                                                                                                            else if (cmd == 503) SendMessage(hEdit, WM_PASTE, 0, 0);
                                                                                                                            else if (cmd == 504) SendMessage(hEdit, EM_SETSEL, 0, -1);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static LRESULT CALLBACK EditNoDefaultMenuProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
                                                                                                                            if (msg == WM_CONTEXTMENU) {
                                                                                                                                int x = (short)LOWORD(l);
                                                                                                                                int y = (short)HIWORD(l);
                                                                                                                                if (x == -1 && y == -1) {
                                                                                                                                    RECT r; GetWindowRect(h, &r);
                                                                                                                                    x = r.left + 10; y = r.top + 10;
                                                                                                                                }
                                                                                                                                ShowEditOnlyMenu(h, x, y);
                                                                                                                                return 0;
                                                                                                                            }
                                                                                                                            WNDPROC old = (h == E.findEdit) ? OldFindEditProc : OldReplaceEditProc;
                                                                                                                            if (old) return CallWindowProc(old, h, msg, w, l);
                                                                                                                            return DefWindowProcW(h, msg, w, l);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static LRESULT CALLBACK FindDlgProc(HWND h, UINT m, WPARAM w, LPARAM l) {
                                                                                                                            switch (m) {
                                                                                                                                case WM_CREATE: {
                                                                                                                                    HINSTANCE hi = (HINSTANCE)GetWindowLongPtr(h, GWLP_HINSTANCE);
                                                                                                                                    wchar_t wFind[256] = {0}, wRep[256] = {0};
                                                                                                                                    Utf8ToWide(E.findText, wFind, 256);
                                                                                                                                    Utf8ToWide(E.replaceText, wRep, 256);
                                                                                                                                    CreateWindowExW(0, L"STATIC", L"Find what:", WS_CHILD | WS_VISIBLE, 10, 12, 75, 20, h, NULL, hi, NULL);
                                                                                                                                    E.findEdit = CreateWindowExW(0, L"EDIT", wFind, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, 90, 10, 195, 22, h, NULL, hi, NULL);
                                                                                                                                    OldFindEditProc = (WNDPROC)SetWindowLongPtr(E.findEdit, GWLP_WNDPROC, (LONG_PTR)EditNoDefaultMenuProc);
                                                                                                                                    CreateWindowExW(0, L"STATIC", L"Replace with:", WS_CHILD | WS_VISIBLE, 10, 40, 80, 20, h, NULL, hi, NULL);
                                                                                                                                    E.replaceEdit = CreateWindowExW(0, L"EDIT", wRep, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, 90, 38, 195, 22, h, NULL, hi, NULL);
                                                                                                                                    OldReplaceEditProc = (WNDPROC)SetWindowLongPtr(E.replaceEdit, GWLP_WNDPROC, (LONG_PTR)EditNoDefaultMenuProc);
                                                                                                                                    CreateWindowExW(0, L"BUTTON", L"Find Next", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP, 295, 10, 110, 22, h, (HMENU)(UINT_PTR)ID_FIND_NEXT, hi, NULL);
                                                                                                                                    CreateWindowExW(0, L"BUTTON", L"Replace One", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 295, 38, 110, 22, h, (HMENU)(UINT_PTR)ID_FIND_REPLACE, hi, NULL);
                                                                                                                                    CreateWindowExW(0, L"BUTTON", L"Replace All", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 295, 66, 110, 22, h, (HMENU)(UINT_PTR)ID_FIND_REPLACE_ALL, hi, NULL);
                                                                                                                                    CreateWindowExW(0, L"BUTTON", L"Close", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 295, 94, 110, 22, h, (HMENU)(UINT_PTR)ID_FIND_CLOSE, hi, NULL);
                                                                                                                                    SetFocus(E.findEdit);
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_COMMAND: {
                                                                                                                                    int id = LOWORD(w);
                                                                                                                                    wchar_t wbuf[256] = {0}, wrbuf[256] = {0};
                                                                                                                                    if (E.findEdit) {
                                                                                                                                        GetWindowTextW(E.findEdit, wbuf, 256);
                                                                                                                                        char *u8 = WideToUtf8Alloc(wbuf, -1);
                                                                                                                                        if (u8) { strncpy(E.findText, u8, 255); E.findText[255] = 0; free(u8); }
                                                                                                                                    }
                                                                                                                                    if (E.replaceEdit) {
                                                                                                                                        GetWindowTextW(E.replaceEdit, wrbuf, 256);
                                                                                                                                        char *u8 = WideToUtf8Alloc(wrbuf, -1);
                                                                                                                                        if (u8) { strncpy(E.replaceText, u8, 255); E.replaceText[255] = 0; free(u8); }
                                                                                                                                    }
                                                                                                                                    if (id == ID_FIND_NEXT) { DoFind(); SetFocus(E.findEdit); }
                                                                                                                                    else if (id == ID_FIND_REPLACE) { DoReplaceOne(); SetFocus(E.findEdit); }
                                                                                                                                    else if (id == ID_FIND_REPLACE_ALL) { DoReplaceAll(); SetFocus(E.findEdit); }
                                                                                                                                    else if (id == ID_FIND_CLOSE || id == IDCANCEL) DestroyWindow(h);
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_CLOSE: DestroyWindow(h); return 0;
                                                                                                                                case WM_DESTROY: E.findDlg = NULL; E.findEdit = NULL; E.replaceEdit = NULL; SetFocus(E.hwnd); return 0;
                                                                                                                            }
                                                                                                                            return DefWindowProcW(h, m, w, l);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void OpenFindDialog(void) {
                                                                                                                            if (E.findDlg) { ShowWindow(E.findDlg, SW_SHOW); SetForegroundWindow(E.findDlg); if (E.findEdit) SetFocus(E.findEdit); return; }
                                                                                                                            static int reg = 0;
                                                                                                                            HINSTANCE hi = (HINSTANCE)GetWindowLongPtr(E.hwnd, GWLP_HINSTANCE);
                                                                                                                            if (!reg) {
                                                                                                                                WNDCLASSW wc = {0};
                                                                                                                                wc.lpfnWndProc = FindDlgProc;
                                                                                                                                wc.hInstance = hi;
                                                                                                                                wc.lpszClassName = L"MiEitFindDlg";
                                                                                                                                wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
                                                                                                                                wc.hCursor = LoadCursor(NULL, IDC_ARROW);
                                                                                                                        if (RegisterClassW(&wc)) reg = 1;
                                                                                                                            }
                                                                                                                            RECT r; GetWindowRect(E.hwnd, &r);
                                                                                                                            E.findDlg = CreateWindowExW(0, L"MiEitFindDlg", L"Find & Replace", WS_POPUP | WS_CAPTION | WS_SYSMENU, r.left + 150, r.top + 100, 420, 155, E.hwnd, NULL, hi, NULL);
                                                                                                                            if (E.findDlg) { ShowWindow(E.findDlg, SW_SHOW); UpdateWindow(E.findDlg); }
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void ApplyFont(void) {
                                                                                                                            E.maxLineWDirty = 1;
                                                                                                                            if (E.fontSize < ED_FONT_MIN) E.fontSize = ED_FONT_MIN;
                                                                                                                            if (E.fontSize > ED_FONT_MAX) E.fontSize = ED_FONT_MAX;
                                                                                                                            if (E.font) DeleteObject(E.font);
                                                                                                                            if (E.fontSmall) DeleteObject(E.fontSmall);
                                                                                                                            HDC tmp = GetDC(NULL);
                                                                                                                            int dpi = tmp ? GetDeviceCaps(tmp, LOGPIXELSY) : 96;
                                                                                                                            if (tmp) ReleaseDC(NULL, tmp);
                                                                                                                            int h = -MulDiv(E.fontSize, dpi, 72);
                                                                                                                            if (h == 0) h = -14;
                                                                                                                            E.font = CreateFontW(h, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
                                                                                                                            E.fontSmall = CreateFontW(-MulDiv(12, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
                                                                                                                            HDC hdc = GetDC(E.hwnd);
                                                                                                                            if (hdc) {
                                                                                                                                HFONT old = (HFONT)SelectObject(hdc, E.font);
                                                                                                                                TEXTMETRIC tm; GetTextMetrics(hdc, &tm);
                                                                                                                                E.lineH = tm.tmHeight + 4;
                                                                                                                                SIZE szM = {0};
                                                                                                                                if (GetTextExtentPoint32W(hdc, L"M", 1, &szM) && szM.cx > 0) E.charW = szM.cx;
                                                                                                                                else E.charW = tm.tmAveCharWidth > 4 ? tm.tmAveCharWidth : 8;
                                                                                                                                SelectObject(hdc, old);
                                                                                                                                ReleaseDC(E.hwnd, hdc);
                                                                                                                            }
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void UpdateStatus(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            const char *name = "Untitled";
                                                                                                                            if (t->file[0]) {
                                                                                                                                const char *b = strrchr(t->file, '\\');
                                                                                                                                if (!b) b = strrchr(t->file, '/');
                                                                                                                                name = b ? b + 1 : t->file;
                                                                                                                            }
                                                                                                                            const char *ext = "Text";
                                                                                                                            if (t->file[0]) {
                                                                                                                                const char *d = strrchr(t->file, '.');
                                                                                                                                if (d) ext = d + 1;
                                                                                                                            }
                                                                                                                            UpdateInputLang();
                                                                                                                            snprintf(E.status, sizeof(E.status),
                                                                                                                            "  %s%s   |   Ln %d, Col %d   |   %d lines   |   %s   |   Zoom %d   |   Wrap %s   |   Find %d/%d   |   File: %s   |   UTF-8   |   KB %s",
                                                                                                                            name, t->dirty ? " *" : "", t->caretLine + 1, t->caretCol + 1, t->lineCount,
                                                                                                                            ext, E.fontSize, E.wrap ? "ON" : "OFF", E.findCur, E.findTotal, EncName(E.encoding), E.langTag);
                                                                                                                            if (E.hwnd) InvalidateRect(E.hwnd, NULL, FALSE);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void SwitchTab(int idx) {
                                                                                                                            if (idx < 0 || idx >= E.tabCount) return;
                                                                                                                            E.curTab = idx;
                                                                                                                            TouchEdit();
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void CloseTabSafe(int idx) {
                                                                                                                            if (E.tabCount <= 1 || idx < 0 || idx >= E.tabCount) return;
                                                                                                                            Buf *t = &E.tabs[idx];
                                                                                                                            if (t->dirty) {
                                                                                                                                int r = MessageBoxA(E.hwnd, "This tab has unsaved changes. Save before closing?", "Save Tab?", MB_YESNOCANCEL);
                                                                                                                                if (r == IDCANCEL) return;
                                                                                                                                if (r == IDYES) {
                                                                                                                                    int old = E.curTab;
                                                                                                                                    E.curTab = idx;
                                                                                                                                    if (!t->file[0]) DoSaveAs();
                                                                                                                                    else DoSaveTab(t);
                                                                                                                                    E.curTab = old;
                                                                                                                                    if (t->dirty) return;
                                                                                                                                }
                                                                                                                            }
                                                                                                                            Buf_FreeLines(t);
                                                                                                                            for (int i = idx; i < E.tabCount - 1; i++) {
                                                                                                                                E.tabs[i] = E.tabs[i + 1];
                                                                                                                                memset(&E.tabs[i + 1], 0, sizeof(Buf));
                                                                                                                            }
                                                                                                                            E.tabCount--;
                                                                                                                            if (E.curTab >= E.tabCount) E.curTab = E.tabCount - 1;
                                                                                                                            TouchEdit();
                                                                                                                            UpdateStatus();
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void ShowToolsMenu(int sx, int sy) {
                                                                                                                            HMENU m = CreatePopupMenu();
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_FIND, "Find & Replace...  Ctrl+F");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_HEX, E.hexMode ? "Hex View: ON" : "Hex View: OFF");
                                                                                                                            AppendMenuA(m, MF_SEPARATOR, 0, NULL);
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_DARK, E.dark ? "Dark Mode: ON" : "Dark Mode: OFF");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_ZOOMIN, "Zoom In  Ctrl++");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_ZOOMOUT, "Zoom Out  Ctrl+-");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_WRAP, E.wrap ? "Word Wrap: ON" : "Word Wrap: OFF");
                                                                                                                            AppendMenuA(m, MF_SEPARATOR, 0, NULL);
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_ENC_UTF8, E.encoding == 0 ? "Encoding: UTF-8 [ON]" : "Encoding: UTF-8");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_ENC_1256, E.encoding == 1 ? "Encoding: Arabic 1256 [ON]" : "Encoding: Arabic 1256");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_ENC_1252, E.encoding == 2 ? "Encoding: Western 1252 [ON]" : "Encoding: Western 1252");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_ENC_UTF16, E.encoding == 3 ? "Encoding: UTF-16 LE [ON]" : "Encoding: UTF-16 LE");
                                                                                                                            AppendMenuA(m, MF_SEPARATOR, 0, NULL);
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_STATS, "File Info");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_UNDO, "Undo  Ctrl+Z");
                                                                                                                            int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_RIGHTBUTTON, sx, sy, 0, E.hwnd, NULL);
                                                                                                                            DestroyMenu(m);
                                                                                                                            if (cmd) SendMessage(E.hwnd, WM_COMMAND, (WPARAM)cmd, 0);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void ShowContextMenu(int sx, int sy) {
                                                                                                                            HMENU m = CreatePopupMenu();
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_CTX_COPY, "Copy\tCtrl+C");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_CTX_CUT, "Cut\tCtrl+X");
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_CTX_PASTE, "Paste\tCtrl+V");
                                                                                                                            AppendMenuA(m, MF_SEPARATOR, 0, NULL);
                                                                                                                            AppendMenuA(m, MF_STRING, IDM_CTX_SELECTALL, "Select All\tCtrl+A");
                                                                                                                            int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_RIGHTBUTTON, sx, sy, 0, E.hwnd, NULL);
                                                                                                                            DestroyMenu(m);
                                                                                                                            if (cmd) SendMessage(E.hwnd, WM_COMMAND, (WPARAM)cmd, 0);
                                                                                                                        }
                                                                                                                        
                                                                                                                        static int ButtonAt(int x, int y) {
                                                                                                                            RECT rc; GetClientRect(E.hwnd, &rc);
                                                                                                                            if (y >= 0 && y < ED_HEADER_H) {
                                                                                                                                if (x >= rc.right - 108 && x < rc.right - 72) return 300;
                                                                                                                                if (x >= rc.right - 72 && x < rc.right - 36) return 301;
                                                                                                                                if (x >= rc.right - 36 && x < rc.right) return 302;
                                                                                                                                return 303;
                                                                                                                            }
                                                                                                                            if (y >= ED_HEADER_H && y < ED_HEADER_H + ED_TABBAR_H) {
                                                                                                                                int idx = (x - 4) / 160;
                                                                                                                                if (idx >= 0 && idx < E.tabCount) return 100 + idx;
                                                                                                                                if (idx == E.tabCount && E.tabCount < ED_MAX_TABS) return 200;
                                                                                                                            }
                                                                                                                            if (y >= HScrollTop() && y < BottomBarTop()) return 400;
                                                                                                                            if (y >= BottomBarTop() && y < BottomBarTop() + ED_BOTTOM_H) {
                                                                                                                                int idx = (x - 8) / 84;
                                                                                                                                if (idx >= 0 && idx < 5 && (x - 8) % 84 < 76) return idx;
                                                                                                                                return -2;
                                                                                                                            }
                                                                                                                            return -1;
                                                                                                                        }
                                                                                                                        
                                                                                                                        static void Editor_Init(void) {
                                                                                                                            memset(&E, 0, sizeof(E));
                                                                                                                            E.tabCount = 1; E.curTab = 0; E.fontSize = 14; E.dark = 1;
                                                                                                                            E.maxLineWDirty = 1; E.synDirty = 1;
                                                                                                                            E.hoverLine = -1; E.hoverBtn = -1; E.hoverTab = -1; E.hoverClose = -1; E.hoverHdr = -1;
                                                                                                                            for (int i = 0; i < ED_MAX_TABS; i++) Buf_Init(&E.tabs[i]);
                                                                                                                            strcpy(E.tabs[0].lines[0], "// MiEit-Pro - Clean Win32 Text Editor");
                                                                                                                        }
                                                                                                                        
                                                                                                                        
                                                                                                                        /* ---- Auto-close pairs: type ( [ { " ' ` -> inserts the closing one, caret stays inside ---- */
                                                                                                                        static char PairCloseOf(char open) { if (open == '(') return ')'; if (open == '[') return ']'; if (open == '{') return '}'; if (open == '"' || open == '\'' || open == '`') return open; return 0; }
                                                                                                                        static int IsPairOpen(char c) { return c == '(' || c == '[' || c == '{' || c == '"' || c == '\'' || c == '`'; }
                                                                                                                        static int IsPairClose(char c) { return c == ')' || c == ']' || c == '}' || c == '"' || c == '\'' || c == '`'; }
                                                                                                                        static int TypePair(wchar_t wc) {
                                                                                                                            if (wc < 32 || wc > 127) return 0;
                                                                                                                            char ch = (char)wc;
                                                                                                                            if (!IsPairOpen(ch) && !IsPairClose(ch)) return 0;
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (t->selActive) return 0; /* selection: normal insert replaces it */
                                                                                                                            char *lp = Buf_AllocLine(t, t->caretLine);
                                                                                                                            if (!lp) return 0;
                                                                                                                            int len = (int)strlen(lp);
                                                                                                                            int col = t->caretCol; if (col < 0) col = 0; if (col > len) col = len;
                                                                                                                            /* Type-over: caret is already before the closing char -> just move past it, do not insert a second one. */
                                                                                                                            if (IsPairClose(ch) && col < len && lp[col] == ch) { t->caretCol = col + 1; t->dirty = 1; TouchEdit(); return 1; }
                                                                                                                            /* Quotes: do not auto-close after / before a word char (apostrophe in don't, char in 'a' handled by type-over above, identifier' ). */
                                                                                                                            if (ch == '"' || ch == '\'' || ch == '`') {
                                                                                                                                if ((col > 0 && (isalnum((unsigned char)lp[col - 1]) || lp[col - 1] == '_')) || (col < len && (isalnum((unsigned char)lp[col]) || lp[col] == '_'))) return 0;
                                                                                                                                char pair[2] = {ch, ch}; InsertUtf8(pair, 2); t->caretCol = col + 1; return 1;
                                                                                                                            }
                                                                                                                            if (ch == '(' || ch == '[' || ch == '{') {
                                                                                                                                char pair[2] = {ch, PairCloseOf(ch)}; InsertUtf8(pair, 2); t->caretCol = col + 1; return 1;
                                                                                                                            }
                                                                                                                            return 0; /* a lone closing bracket with nothing to close -> insert normally */
                                                                                                                        }
                                                                                                                        static int TryBackspacePair(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (t->selActive) return 0;
                                                                                                                            char *lp = Buf_AllocLine(t, t->caretLine);
                                                                                                                            if (!lp) return 0;
                                                                                                                            int len = (int)strlen(lp);
                                                                                                                            int col = t->caretCol;
                                                                                                                            if (col > 0 && col < len && IsPairOpen(lp[col - 1]) && PairCloseOf(lp[col - 1]) == lp[col]) { Backspace(); DeleteChar(); return 1; }
                                                                                                                            return 0;
                                                                                                                        }
                                                                                                                        static int IsBetweenPair(void) {
                                                                                                                            Buf *t = CurBuf();
                                                                                                                            if (t->selActive) return 0;
                                                                                                                            char *lp = Buf_AllocLine(t, t->caretLine);
                                                                                                                            if (!lp) return 0;
                                                                                                                            int len = (int)strlen(lp);
                                                                                                                            int col = t->caretCol;
                                                                                                                            if (col > 0 && col < len && IsPairOpen(lp[col - 1]) && PairCloseOf(lp[col - 1]) == lp[col]) return 1;
                                                                                                                            return 0;
                                                                                                                        }
                                                                                                                        static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
                                                                                                                            switch (msg) {
                                                                                                                                case WM_CREATE:
                                                                                                                                E.hwnd = hwnd;
                                                                                                                                Editor_Init();
                                                                                                                                E.hwnd = hwnd;
                                                                                                                                ApplyFont();
                                                                                                                                UpdateStatus();
                                                                                                                                return 0;
                                                                                                                                case WM_SIZE:
                                                                                                                                ClampScroll();
                                                                                                                                ClampScrollX();
                                                                                                                                InvalidateRect(hwnd, NULL, FALSE);
                                                                                                                                return 0;
                                                                                                                                case WM_NCHITTEST: {
                                                                                                                                    POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
                                                                                                                                    ScreenToClient(hwnd, &pt);
                                                                                                                                    RECT rc; GetClientRect(hwnd, &rc);
                                                                                                                                    int bx = 6;
                                                                                                                                    if (pt.x < bx && pt.y < bx) return HTTOPLEFT;
                                                                                                                                    if (pt.x > rc.right - bx && pt.y < bx) return HTTOPRIGHT;
                                                                                                                                    if (pt.x < bx && pt.y > rc.bottom - bx) return HTBOTTOMLEFT;
                                                                                                                                    if (pt.x > rc.right - bx && pt.y > rc.bottom - bx) return HTBOTTOMRIGHT;
                                                                                                                                    if (pt.y < bx) return HTTOP;
                                                                                                                                    if (pt.y > rc.bottom - bx) return HTBOTTOM;
                                                                                                                                    if (pt.x < bx) return HTLEFT;
                                                                                                                                    if (pt.x > rc.right - bx) return HTRIGHT;
                                                                                                                                    if (pt.y >= 0 && pt.y < ED_HEADER_H) {
                                                                                                                                        if (pt.x >= rc.right - 108) return HTCLIENT;
                                                                                                                                        return HTCAPTION;
                                                                                                                                    }
                                                                                                                                    return HTCLIENT;
                                                                                                                                }
                                                                                                                                case WM_SETCURSOR: {
                                                                                                                                    if (LOWORD(lp) != HTCLIENT) break;
                                                                                                                                    POINT pt; GetCursorPos(&pt); ScreenToClient(hwnd, &pt);
                                                                                                                                    int ba = ButtonAt(pt.x, pt.y);
                                                                                                                                    RECT rc2; GetClientRect(hwnd, &rc2);
                                                                                                                                    if (ba != -1) { SetCursor(LoadCursor(NULL, IDC_HAND)); return TRUE; }
                                                                                                                                    if (pt.x >= rc2.right - ED_SCROLL_W && pt.y >= ContentTop() && pt.y < ContentBottom()) {
                                                                                                                                        SetCursor(LoadCursor(NULL, IDC_HAND)); return TRUE;
                                                                                                                                    }
                                                                                                                                    if (pt.y >= ContentTop() && pt.y < ContentBottom() && pt.x >= ED_GUTTER_W && pt.x < rc2.right - ED_SCROLL_W) {
                                                                                                                                        SetCursor(LoadCursor(NULL, IDC_IBEAM)); return TRUE;
                                                                                                                                    }
                                                                                                                                    SetCursor(LoadCursor(NULL, IDC_ARROW));
                                                                                                                                    return TRUE;
                                                                                                                                }
                                                                                                                                case WM_ERASEBKGND:
                                                                                                                                return 1;
                                                                                                                                case WM_PAINT:
                                                                                                                                DoPaint(hwnd);
                                                                                                                                return 0;
                                                                                                                                case WM_MOUSEMOVE: {
                                                                                                                                    int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
                                                                                                                                    RECT rc; GetClientRect(hwnd, &rc);
                                                                                                                                    E.hoverBtn = -1; E.hoverTab = -1; E.hoverHdr = -1; E.hoverLine = -1; E.hoverClose = -1;
                                                                                                                                    int ba = ButtonAt(x, y);
                                                                                                                                    if (ba >= 300 && ba <= 302) E.hoverHdr = ba;
                                                                                                                                    else if (ba >= 100 && ba < 100 + E.tabCount) {
                                                                                                                                        int idx = ba - 100;
                                                                                                                                        E.hoverTab = idx;
                                                                                                                                        int tx = 4 + idx * 160;
                                                                                                                                        if (E.tabCount > 1 && x >= tx + 138 && x < tx + 156 && y >= ED_HEADER_H + 5 && y < ED_HEADER_H + 23)
                                                                                                                                        E.hoverClose = idx;
                                                                                                                                    } else if (ba == 200) E.hoverTab = 200;
                                                                                                                                    else if (ba >= 0 && ba < 4) E.hoverBtn = ba;
                                                                                                                                    else if (y >= ContentTop() && y < ContentBottom() && !E.hexMode) {
                                                                                                                                        int li2, co2;
                                                                                                                                        CaretFromXY(x, y, &li2, &co2);
                                                                                                                                        E.hoverLine = li2;
                                                                                                                                    }
                                                                                                                                    if (E.scrollDrag) {
                                                                                                                                        int trackH = ContentBottom() - ContentTop();
                                                                                                                                        int totalLines = CurBuf()->lineCount > 0 ? CurBuf()->lineCount : 1;
                                                                                                                                        int vis = VisibleLines();
                                                                                                                                        if (trackH > 0 && totalLines > vis) {
                                                                                                                                            int dy = y - E.scrollDragY;
                                                                                                                                            CurBuf()->scrollY = E.scrollDragScroll + (dy * (totalLines - vis)) / trackH;
                                                                                                                                            ClampScroll();
                                                                                                                                        }
                                                                                                                                    } else if (E.hScrollDrag) {
                                                                                                                                        int trackW = rc.right - ED_SCROLL_W - ED_GUTTER_W;
                                                                                                                                        int maxX = MaxScrollX();
                                                                                                                                        if (trackW > 0 && maxX > 0) {
                                                                                                                                            int dx = x - E.hScrollDragX;
                                                                                                                                            CurBuf()->scrollX = E.hScrollDragScroll + (dx * maxX) / trackW;
                                                                                                                                            ClampScrollX();
                                                                                                                                        }
                                                                                                                                    } else if (E.dragging && !E.hexMode) {
                                                                                                                                        int li, co;
                                                                                                                                        CaretFromXY(x, y, &li, &co);
                                                                                                                                        Buf *t = CurBuf();
                                                                                                                                        t->caretLine = li; t->caretCol = co;
                                                                                                                                        t->selActive = 1; t->selL1 = E.dragL; t->selC1 = E.dragC;
                                                                                                                                        t->selL2 = li; t->selC2 = co;
                                                                                                                                        UpdateStatus();
                                                                                                                                    }
                                                                                                                                    InvalidateRect(hwnd, NULL, FALSE);
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_LBUTTONDOWN: {
                                                                                                                                    int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
                                                                                                                                    RECT rc; GetClientRect(hwnd, &rc);
                                                                                                                                    SetFocus(hwnd);
                                                                                                                                    int ba = ButtonAt(x, y);
                                                                                                                                    if (ba == 300) { ShowWindow(hwnd, SW_MINIMIZE); return 0; }
                                                                                                                                    if (ba == 301) { ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE); return 0; }
                                                                                                                                    if (ba == 302) { PostMessage(hwnd, WM_CLOSE, 0, 0); return 0; }
                                                                                                                                    if (ba >= 100 && ba < 100 + E.tabCount) {
                                                                                                                                        int idx = ba - 100;
                                                                                                                                        int tx = 4 + idx * 160;
                                                                                                                                        if (E.tabCount > 1 && x >= tx + 138 && x < tx + 156) CloseTabSafe(idx);
                                                                                                                                        else SwitchTab(idx);
                                                                                                                                        return 0;
                                                                                                                                    }
                                                                                                                                    if (ba == 200 && E.tabCount < ED_MAX_TABS) {
                                                                                                                                        E.curTab = E.tabCount++;
                                                                                                                                        Buf_Init(&E.tabs[E.curTab]);
                                                                                                                                        UpdateStatus();
                                                                                                                                        return 0;
                                                                                                                                    }
                                                                                                                                    if (ba == 0) { SendMessage(hwnd, WM_COMMAND, IDM_NEW, 0); return 0; }
                                                                                                                                    if (ba == 1) { SendMessage(hwnd, WM_COMMAND, IDM_OPEN, 0); return 0; }
                                                                                                                                    if (ba == 2) { SendMessage(hwnd, WM_COMMAND, IDM_SAVE, 0); return 0; }
                                                                                                                                    if (ba == 4) { SendMessage(hwnd, WM_COMMAND, IDM_WRAP, 0); return 0; }
                                                                                                                                    if (ba == 3) {
                                                                                                                                        POINT pt = {8 + 3 * 84, BottomBarTop()};
                                                                                                                                        ClientToScreen(hwnd, &pt);
                                                                                                                                        ShowToolsMenu(pt.x, pt.y);
                                                                                                                                        return 0;
                                                                                                                                    }
                                                                                                                                    if (ba == 400) {
                                                                                                                                        E.hScrollDrag = 1; E.hScrollDragX = x; E.hScrollDragScroll = CurBuf()->scrollX;
                                                                                                                                        SetCapture(hwnd);
                                                                                                                                        return 0;
                                                                                                                                    }
                                                                                                                                    if (x >= rc.right - ED_SCROLL_W && y >= ContentTop() && y < ContentBottom()) {
                                                                                                                                        E.scrollDrag = 1; E.scrollDragY = y; E.scrollDragScroll = CurBuf()->scrollY;
                                                                                                                                        SetCapture(hwnd);
                                                                                                                                        return 0;
                                                                                                                                    }
                                                                                                                                    if (y >= ContentTop() && y < ContentBottom()) {
                                                                                                                                        if (E.hexMode) {
                                                                                                                                            int row = CurBuf()->scrollY + (y - ContentTop()) / E.lineH;
                                                                                                                                            int col = (x - ED_GUTTER_W - 4 - 10 * E.charW) / (3 * E.charW);
                                                                                                                                            if (col >= 0 && col < 16 && row >= 0) {
                                                                                                                                                E.hexOff = row * 16 + col;
                                                                                                                                                E.hexNibble = 0;
                                                                                                                                                InvalidateRect(hwnd, NULL, FALSE);
                                                                                                                                            }
                                                                                                                                        } else {
                                                                                                                                            int li, co;
                                                                                                                                            CaretFromXY(x, y, &li, &co);
                                                                                                                                            Buf *t = CurBuf();
                                                                                                                                            t->caretLine = li; t->caretCol = co;
                                                                                                                                            t->selActive = 0;
                                                                                                                                            E.dragging = 1; E.dragL = li; E.dragC = co;
                                                                                                                                            SetCapture(hwnd);
                                                                                                                                            UpdateStatus();
                                                                                                                                        }
                                                                                                                                    }
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_LBUTTONUP:
                                                                                                                                if (E.dragging || E.scrollDrag || E.hScrollDrag) {
                                                                                                                                    E.dragging = 0; E.scrollDrag = 0; E.hScrollDrag = 0;
                                                                                                                                    ReleaseCapture();
                                                                                                                                }
                                                                                                                                return 0;
                                                                                                                                case WM_RBUTTONDOWN: {
                                                                                                                                    POINT pt = {(short)LOWORD(lp), (short)HIWORD(lp)};
                                                                                                                                    ClientToScreen(hwnd, &pt);
                                                                                                                                    ShowContextMenu(pt.x, pt.y);
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_MOUSEWHEEL: {
                                                                                                                                    int z = GET_WHEEL_DELTA_WPARAM(wp);
                                                                                                                                    CurBuf()->scrollY -= (z > 0) ? 3 : -3;
                                                                                                                                    ClampScroll();
                                                                                                                                    InvalidateRect(hwnd, NULL, FALSE);
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_INPUTLANGCHANGE: {
                                                                                                                                    UpdateStatus();
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_CHAR: {
                                                                                                                                    /* AltGr sends Ctrl+Alt: that IS typing ([ { @ ...), not a shortcut. */
                                                                                                                                    if ((GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)) return 0;
                                                                                                                                    wchar_t wc = (wchar_t)wp;
                                                                                                                                    if (!IsWindowUnicode(hwnd) && wp >= 0x80 && wp <= 0xFF) {
                                                                                                                                        char b = (char)wp;
                                                                                                                                        wchar_t w2 = 0;
                                                                                                                                        if (MultiByteToWideChar(CP_ACP, 0, &b, 1, &w2, 1) > 0) wc = w2;
                                                                                                                                    }
                                                                                                                                    if (E.hexMode) {
                                                                                                                                        int hv = HexVal((int)wc);
                                                                                                                                        if (hv >= 0) HexEditNibble(hv);
                                                                                                                                        return 0;
                                                                                                                                    }
                                                                                                                                    if (wc == L'\r') { PushUndoTyping(); if (IsBetweenPair()) { NewLine(); NewLine(); MoveCaret(-1, 0, 0); } else NewLine(); EnsureCaretVisible(); UpdateStatus(); return 0; }
                                                                                                                                    if (wc == L'\b') { PushUndoTyping(); if (!TryBackspacePair()) Backspace(); EnsureCaretVisible(); UpdateStatus(); return 0; }
                                                                                                                                    if (wc == L'\t') { PushUndoTyping(); InsertUtf8("    ", 4); EnsureCaretVisible(); UpdateStatus(); return 0; }
                                                                                                                                    if (wc >= 32) { PushUndoTyping(); if (!TypePair(wc)) InsertWideChar(wc); EnsureCaretVisible(); UpdateStatus(); }
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_SYSCHAR: {
                                                                                                                                    wchar_t wc = (wchar_t)wp;
                                                                                                                                    if (wc >= 32 && !E.hexMode) { PushUndoTyping(); if (!TypePair(wc)) InsertWideChar(wc); EnsureCaretVisible(); UpdateStatus(); }
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_KEYDOWN: {
                                                                                                                                    int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                                                                                                                                    int alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
                                                                                                                                    int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                                                                                                                                    if (ctrl && !alt) {
                                                                                                                                        if (wp == 'N') { SendMessage(hwnd, WM_COMMAND, IDM_NEW, 0); return 0; }
                                                                                                                                        if (wp == 'O') { SendMessage(hwnd, WM_COMMAND, IDM_OPEN, 0); return 0; }
                                                                                                                                        if (wp == 'S') { SendMessage(hwnd, WM_COMMAND, IDM_SAVE, 0); return 0; }
                                                                                                                                        if (wp == 'Z') { SendMessage(hwnd, WM_COMMAND, IDM_UNDO, 0); return 0; }
                                                                                                                                        if (wp == 'F') { SendMessage(hwnd, WM_COMMAND, IDM_FIND, 0); return 0; }
                                                                                                                                        if (wp == 'A') { SelectAll(); return 0; }
                                                                                                                                        if (wp == 'C') { CopySel(); return 0; }
                                                                                                                                        if (wp == 'X') { CutSel(); return 0; }
                                                                                                                                        if (wp == 'V') { PasteClip(); return 0; }
                                                                                                                                        if (wp == VK_OEM_PLUS || wp == VK_ADD) { SendMessage(hwnd, WM_COMMAND, IDM_ZOOMIN, 0); return 0; }
                                                                                                                                        if (wp == VK_OEM_MINUS || wp == VK_SUBTRACT) { SendMessage(hwnd, WM_COMMAND, IDM_ZOOMOUT, 0); return 0; }
                                                                                                                                    }
                                                                                                                                    if (E.hexMode) {
                                                                                                                                        if (wp == VK_LEFT && E.hexOff > 0) { E.hexOff--; E.hexNibble = 0; HexEnsureVisible(); InvalidateRect(hwnd, NULL, FALSE); }
                                                                                                                                        else if (wp == VK_RIGHT) { E.hexOff++; E.hexNibble = 0; HexEnsureVisible(); InvalidateRect(hwnd, NULL, FALSE); }
                                                                                                                                        else if (wp == VK_UP && E.hexOff >= 16) { E.hexOff -= 16; E.hexNibble = 0; HexEnsureVisible(); InvalidateRect(hwnd, NULL, FALSE); }
                                                                                                                                        else if (wp == VK_DOWN) { E.hexOff += 16; E.hexNibble = 0; HexEnsureVisible(); InvalidateRect(hwnd, NULL, FALSE); }
                                                                                                                                        return 0;
                                                                                                                                    }
                                                                                                                                    if (wp == VK_UP) MoveCaret(-1, 0, shift);
                                                                                                                                    else if (wp == VK_DOWN) MoveCaret(1, 0, shift);
                                                                                                                                    else if (wp == VK_LEFT) MoveCaret(0, -1, shift);
                                                                                                                                    else if (wp == VK_RIGHT) MoveCaret(0, 1, shift);
                                                                                                                                    else if (wp == VK_HOME) { CurBuf()->caretCol = 0; if (!shift) CurBuf()->selActive = 0; EnsureCaretVisible(); UpdateStatus(); }
                                                                                                                                    else if (wp == VK_END) {
                                                                                                                                        Buf *t = CurBuf();
                                                                                                                                        t->caretCol = t->lines[t->caretLine] ? (int)strlen(t->lines[t->caretLine]) : 0;
                                                                                                                                        if (!shift) t->selActive = 0;
                                                                                                                                        EnsureCaretVisible(); UpdateStatus();
                                                                                                                                    } else if (wp == VK_PRIOR) MoveCaret(-VisibleLines(), 0, shift);
                                                                                                                                    else if (wp == VK_NEXT) MoveCaret(VisibleLines(), 0, shift);
                                                                                                                                    else if (wp == VK_DELETE) { PushUndoTyping(); DeleteChar(); EnsureCaretVisible(); UpdateStatus(); }
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_COMMAND: {
                                                                                                                                    int id = LOWORD(wp);
                                                                                                                                    if (id == IDM_NEW) {
                                                                                                                                        if (E.tabCount < ED_MAX_TABS) {
                                                                                                                                            E.curTab = E.tabCount++;
                                                                                                                                            Buf_Init(&E.tabs[E.curTab]);
                                                                                                                                            UpdateStatus();
                                                                                                                                        }
                                                                                                                                    } else if (id == IDM_OPEN) DoOpen();
                                                                                                                                    else if (id == IDM_SAVE) { if (!DoSaveTab(CurBuf())) DoSaveAs(); }
                                                                                                                                    else if (id == IDM_SAVEAS) DoSaveAs();
                                                                                                                                    else if (id == IDM_CLOSETAB) CloseTabSafe(E.curTab);
                                                                                                                                    else if (id == IDM_EXIT) PostMessage(hwnd, WM_CLOSE, 0, 0);
                                                                                                                                    else if (id == IDM_DARK) { E.dark = !E.dark; InvalidateRect(hwnd, NULL, FALSE); }
                                                                                                                                    else if (id == IDM_ZOOMIN) { E.fontSize += 2; ApplyFont(); UpdateStatus(); }
                                                                                                                                    else if (id == IDM_ZOOMOUT) { E.fontSize -= 2; ApplyFont(); UpdateStatus(); }
                                                                                                                                    else if (id == IDM_WRAP) { E.wrap = !E.wrap; ClampScrollX(); UpdateStatus(); }
                                                                                                                                    else if (id == IDM_HEX) { E.hexMode = !E.hexMode; ClampScroll(); UpdateStatus(); }
                                                                                                                                    else if (id == IDM_UNDO) DoUndo();
                                                                                                                                    else if (id == IDM_FIND) OpenFindDialog();
                                                                                                                                    else if (id == IDM_ENC_UTF8) ReloadWithEncoding(0);
                                                                                                                                    else if (id == IDM_ENC_1256) ReloadWithEncoding(1);
                                                                                                                                    else if (id == IDM_ENC_1252) ReloadWithEncoding(2);
                                                                                                                                    else if (id == IDM_ENC_UTF16) ReloadWithEncoding(3);
                                                                                                                                    else if (id == IDM_CTX_COPY) CopySel();
                                                                                                                                    else if (id == IDM_CTX_CUT) CutSel();
                                                                                                                                    else if (id == IDM_CTX_PASTE) PasteClip();
                                                                                                                                    else if (id == IDM_CTX_SELECTALL) SelectAll();
                                                                                                                                    else if (id == IDM_STATS) {
                                                                                                                                        Buf *t = CurBuf();
                                                                                                                                        size_t chars = 0;
                                                                                                                                        for (int i = 0; i < t->lineCount; i++) chars += t->lines[i] ? strlen(t->lines[i]) : 0;
                                                                                                                                        char info[256];
                                                                                                                                        snprintf(info, sizeof(info), "Lines: %d\nBytes: %zu\nEncoding: %s", t->lineCount, chars, EncName(E.encoding));
                                                                                                                                        MessageBoxA(hwnd, info, "File Info", MB_OK);
                                                                                                                                    }
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_CLOSE: {
                                                                                                                                    for (int i = 0; i < E.tabCount; i++) {
                                                                                                                                        if (E.tabs[i].dirty) {
                                                                                                                                            int r = MessageBoxA(hwnd, "You have unsaved changes. Exit anyway?", "Exit", MB_YESNO);
                                                                                                                                            if (r == IDNO) return 0;
                                                                                                                                            break;
                                                                                                                                        }
                                                                                                                                    }
                                                                                                                                    DestroyWindow(hwnd);
                                                                                                                                    return 0;
                                                                                                                                }
                                                                                                                                case WM_DESTROY:
                                                                                                                                if (E.font) DeleteObject(E.font);
                                                                                                                                if (E.fontSmall) DeleteObject(E.fontSmall);
                                                                                                                                for (int i = 0; i < ED_MAX_TABS; i++) Buf_FreeLines(&E.tabs[i]);
                                                                                                                                for (int i = 0; i < E.undoTop; i++) free(E.undoText[i]);
                                                                                                                                PostQuitMessage(0);
                                                                                                                                return 0;
                                                                                                                            }
                                                                                                                            return DefWindowProcW(hwnd, msg, wp, lp);
                                                                                                                        }
                                                                                                                        
                                                                                                                        int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show) {
                                                                                                                            (void)hPrev; (void)cmd;
                                                                                                                            SetProcessDPIAware();
                                                                                                                            WNDCLASSW wc = {0};
                                                                                                                            wc.lpfnWndProc = WndProc;
                                                                                                                            wc.hInstance = hInst;
                                                                                                                            wc.lpszClassName = L"MiEitProWnd";
                                                                                                                            wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
                                                                                                                            wc.hCursor = LoadCursor(NULL, IDC_IBEAM);
                                                                                                                            RegisterClassW(&wc);
                                                                                                                            HWND hwnd = CreateWindowExW(0, L"MiEitProWnd", L"MiEit-Pro",
                                                                                                                            WS_POPUP | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CLIPCHILDREN,
                                                                                                                            CW_USEDEFAULT, CW_USEDEFAULT, 1000, 650, NULL, NULL, hInst, NULL);
                                                                                                                            ShowWindow(hwnd, show);
                                                                                                                            UpdateWindow(hwnd);
                                                                                                                            MSG msg;
                                                                                                                            while (GetMessage(&msg, NULL, 0, 0)) {
                                                                                                                                if (E.findDlg && IsDialogMessage(E.findDlg, &msg)) continue;
                                                                                                                                TranslateMessage(&msg);
                                                                                                                                DispatchMessage(&msg);
                                                                                                                            }
                                                                                                                            return (int)msg.wParam;
                                                                                                                        }
                                                                                                                        
                                                                                                                        
