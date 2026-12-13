/* MiEit-Sample.2-fix - Find + Replace + Hex Edit + Encoding - Build: zig cc main.c -o MiniEdit.exe -Oz -s -flto -ffunction-sections -fdata-sections -Wl,--gc-sections,--strip-all -target x86_64-windows-gnu -lgdi32 -lcomdlg32 -luser32 -lkernel32 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>
#include <ctype.h>
#define ED_MAX_LINES 20000
#define ED_MAX_LINE 2048
#define ED_MAX_TABS 8
#define ED_MAX_UNDO 50
#define ED_TAB_W 160
#define ED_GUTTER_W 56
#define ED_HEADER_H 24
#define ED_TABBAR_H 28
#define ED_BOTTOM_H 38
#define ED_STATUS_H 20
#define ED_HSCROLL_H 16
#define IDM_WRAP 206
#define ED_SCROLL_W 14
#define ED_FONT_MIN 10
#define ED_FONT_MAX 28
#define IDM_NEW 101
#define IDM_OPEN 102
#define IDM_SAVE 103
#define IDM_SAVEAS 104
#define IDM_EXIT 105
#define IDM_DARK 201
#define IDM_ZOOMIN 203
#define IDM_ZOOMOUT 204
#define IDM_STATS 304
#define IDM_UNDO 307
#define IDM_FIND 308
#define IDM_HEX 309
#define IDM_ENC_UTF8 310
#define IDM_ENC_1256 311
#define IDM_ENC_1252 312
#define IDM_ENC_UTF16 313
#define IDM_CLOSETAB 402
#define ID_FIND_EDIT 9001
#define ID_FIND_NEXT 9002
#define ID_FIND_CLOSE 9003
#define ID_FIND_REPLACE 9004
#define ID_FIND_REPLACE_ALL 9005
#define IDM_CTX_COPY 501
#define IDM_CTX_CUT 502
#define IDM_CTX_PASTE 503
#define IDM_CTX_SELECTALL 504
typedef struct {
  char file[MAX_PATH];
  char *lines[ED_MAX_LINES];
  int lineCount, caretLine, caretCol, scrollY, scrollX;
  int dirty, selActive, selL1, selC1, selL2, selC2;
  unsigned char cmt[ED_MAX_LINES];
}
Buf;
typedef struct {
  Buf buf;
}
Tab;
typedef struct {
  HWND hwnd, findDlg, findEdit, replaceEdit;
  Tab tabs[ED_MAX_TABS];
  int tabCount, curTab;
  HFONT font, fontSmall;
  int fontSize, lineH, charW;
  int dark;
  int hexMode;
  int encoding;
  int hexOff;
  int hexNibble;
  int hoverLine;
  int hoverBtn;
  int hoverTab;
  int hoverClose;
  int hoverHdr;
  int scrollDrag, scrollDragY, scrollDragScroll;
  int dragging, dragL, dragC;
  int wrap;
  int hScrollDrag, hScrollDragX, hScrollDragScroll;
  char findText[256];
  char replaceText[256];
  int findTotal, findCur;
  char *undoText[ED_MAX_UNDO];
  int undoTab[ED_MAX_UNDO], undoTop;
  int maxLineWCache;
  int maxLineWDirty;
  int synDirty;
  DWORD lastUndoTick;
  int undoTyping;
  char status[512];
}
Editor;
static Editor E;
static void TouchEdit(void){
  E.maxLineWDirty=1;
  E.synDirty=1;
}
static Buf* CurBuf(void){
  return &E.tabs[E.curTab].buf;
}
static void Editor_Init(void);
static void Buf_Init(Buf *b);
static void Buf_FreeLines(Buf *b);
static void Buf_AllocLine(Buf *b,int idx);
static char* Buf_Join(Buf *b);
static void Buf_Split(Buf *b,const char *txt);
static void PushUndo(void);
static void DoUndo(void);
static void UpdateStatus(void);
static void ApplyFont(void);
static int VisibleLines(void);
static void ClampScroll(void);
static int Utf8ToWide(const char *u,wchar_t *o,int cap);
static int Utf8CharLen(unsigned char c);
static int CaretX(HDC hdc,const char *line,int byteCol);
static int PrefixW(HDC hdc,const char *s,int byteCol);
static int LangOfFile(void);
static int KwKind(int lang,const char *w);
static void RecomputeCmt(Buf *b);
static void DrawTok(HDC hdc,int x,int y,const char *s,int st,int n,COLORREF col);
static const char* EncName(int e);
static int EncCP(int e);
static char* ReadFileEncoded(const char *pathA,int enc);
static int WriteFileEncoded(const char *pathA,const char *txt,int enc);
static void ReloadWithEncoding(int enc);
static void DoOpen(void);
static void DoSaveAs(void);
static int DoSaveTab(Buf *b);
static void DoFind(void);
static void DoReplaceOne(void);
static void DoReplaceAll(void);
static void OpenFindDialog(void);
static void InsertUtf8(const char *bytes,int n);
static void InsertCharAscii(char ch);
static void Backspace(void);
static void DeleteChar(void);
static void NewLine(void);
static void CopySel(void);
static void PasteClip(void);
static void CutSel(void);
static void DeleteSel(void);
static int ButtonAt(int x,int y);
static void MoveCaret(int dl,int dc);
static void EnsureCaretVisible(void);
static void DrawLine(HDC hdc,int li,int y);
static int TabCloseHit(int idx,int x,int y){
  int tx=4+idx*ED_TAB_W;
  if(y<ED_HEADER_H+5) return 0;
  if(y>=ED_HEADER_H+23) return 0;
  if(x<tx+ED_TAB_W-22) return 0;
  if(x>=tx+ED_TAB_W-4) return 0;
  return 1;
}
static void DoPaint(HWND hwnd);
static HMENU MakeMenu(void);
static void CloseTabSafe(int idx);
static void SwitchTab(int idx);
static int ContentTop(void);
static int ContentBottom(void);
static int BottomBarTop(void);
static int HScrollTop(void);
static int CharsPerRow(void);
static int SegCountLine(int li);
static int MaxScrollX(void);
static void ClampScrollX(void);
static void ShowToolsMenu(int sx,int sy);
static void DrawLineSeg(HDC hdc,int li,int y,int seg);
static LRESULT CALLBACK FindDlgProc(HWND h,UINT m,WPARAM w,LPARAM l);
static LRESULT CALLBACK WndProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp);
static int Utf8ToWide(const char *u,wchar_t *o,int cap){
  if(!u){
    if(cap>0) o[0]=0;
    return 0;
  }
int n=MultiByteToWideChar(CP_UTF8,0,u,-1,o,cap);
if(n<=0) n=MultiByteToWideChar(CP_ACP,0,u,-1,o,cap);
if(n<=0){
  o[0]=0;
  return 0;
}
return n-1;
}
static int Utf8CharLen(unsigned char c){
  if((c&0x80)==0) return 1;
  if((c&0xE0)==0xC0) return 2;
  if((c&0xF0)==0xE0) return 3;
  if((c&0xF8)==0xF0) return 4;
  return 1;
}
static int PrefixW(HDC hdc,const char *s,int byteCol){
  if(!s||byteCol<=0) return 0;
  int l=(int)strlen(s);
  if(byteCol>l) byteCol=l;
  if(byteCol<=0) return 0;
  char tmp[ED_MAX_LINE];
  if(byteCol>=ED_MAX_LINE-1) byteCol=ED_MAX_LINE-2;
  memcpy(tmp,s,byteCol);
  tmp[byteCol]=0;
  wchar_t w[ED_MAX_LINE];
  int wn=Utf8ToWide(tmp,w,ED_MAX_LINE);
  SIZE sz={
    0
  }
;
if(wn>0) GetTextExtentPoint32W(hdc,w,wn,&sz);
return sz.cx;
}
static int CaretX(HDC hdc,const char *line,int byteCol){
  if(byteCol<=0) return ED_GUTTER_W;
  if(!line) return ED_GUTTER_W;
  if(E.wrap){
    int cpr=CharsPerRow();
    int inSeg=byteCol%cpr;
    if(inSeg<=0) return ED_GUTTER_W;
    int segStart=byteCol-inSeg;
    int ll=(int)strlen(line);
    if(segStart>ll) segStart=ll;
    if(inSeg>ll-segStart) inSeg=ll-segStart;
    return ED_GUTTER_W+PrefixW(hdc,line+segStart,inSeg);
  }
return ED_GUTTER_W+PrefixW(hdc,line,byteCol)-CurBuf()->scrollX;
}
static void Buf_AllocLine(Buf *b,int idx){
  if(idx<0||idx>=ED_MAX_LINES) return;
  if(!b->lines[idx]){
    b->lines[idx]=(char*)calloc(1,ED_MAX_LINE);
  }
}
static void Buf_Init(Buf *b){
  memset(b,0,sizeof(Buf));
  b->lineCount=1;
  Buf_AllocLine(b,0);
}
static void Buf_FreeLines(Buf *b){
  for(int i=0;
  i<ED_MAX_LINES;
  i++) if(b->lines[i]){
    free(b->lines[i]);
    b->lines[i]=NULL;
  }
}
static char* Buf_Join(Buf *b){
  size_t total=0;
  for(int i=0;
  i<b->lineCount;
  i++){
    total+=b->lines[i]?strlen(b->lines[i]):0;
    if(i<b->lineCount-1) total+=1;
  }
char *buf=(char*)malloc(total+1);
char *w=buf;
for(int i=0;
i<b->lineCount;
i++){
  const char *ln=b->lines[i]?b->lines[i]:"";
  size_t l=strlen(ln);
  memcpy(w,ln,l);
  w+=l;
  if(i<b->lineCount-1) *w++='\n';
}
*w=0;
return buf;
}
static void Buf_Split(Buf *b,const char *txt){
  Buf_FreeLines(b);
  int idx=0;
  const char *p=txt;
  while(*p && idx<ED_MAX_LINES){
    Buf_AllocLine(b,idx);
    const char *nl=strchr(p,'\n');
    if(!nl) nl=p+strlen(p);
    size_t l=nl-p;
    if(l>=ED_MAX_LINE) l=ED_MAX_LINE-1;
    memcpy(b->lines[idx],p,l);
    b->lines[idx][l]=0;
    size_t ll=strlen(b->lines[idx]);
    while(ll>0 && b->lines[idx][ll-1]=='\r') b->lines[idx][--ll]=0;
    idx++;
    if(*nl==0) break;
    p=nl+1;
    if(*p==0) break;
  }
if(idx==0) idx=1;
b->lineCount=idx;
b->caretLine=0;
b->caretCol=0;
b->scrollY=0;
b->scrollX=0;
TouchEdit();
}
static void PushUndo(void){
  E.undoTyping=0;
  char *snap=Buf_Join(CurBuf());
  if(E.undoTop>=ED_MAX_UNDO){
    free(E.undoText[0]);
    for(int i=0;
    i<ED_MAX_UNDO-1;
    i++){
      E.undoText[i]=E.undoText[i+1];
      E.undoTab[i]=E.undoTab[i+1];
    }
  E.undoTop=ED_MAX_UNDO-1;
}
E.undoTab[E.undoTop]=E.curTab;
E.undoText[E.undoTop++]=snap;
}
static void PushUndoTyping(void){
  DWORD now=GetTickCount();
  if(E.undoTop>0 && E.undoTyping && (now-E.lastUndoTick)<1500){
    E.lastUndoTick=now;
    return;
  }
PushUndo();
E.undoTyping=1;
E.lastUndoTick=now;
}
static void DoUndo(void){
  if(E.undoTop==0) return;
  E.undoTyping=0;
  char *snap=E.undoText[--E.undoTop];
  int st=E.undoTab[E.undoTop];
  if(st>=0&&st<E.tabCount) E.curTab=st;
  Buf_Split(CurBuf(),snap);
  free(snap);
  UpdateStatus();
}
static int ContentTop(void){
  return ED_HEADER_H+ED_TABBAR_H;
}
static int ContentBottom(void){
  RECT rc;
  GetClientRect(E.hwnd,&rc);
  return rc.bottom-ED_STATUS_H-ED_BOTTOM_H-ED_HSCROLL_H;
}
static int HScrollTop(void){
  RECT rc;
  GetClientRect(E.hwnd,&rc);
  return rc.bottom-ED_STATUS_H-ED_BOTTOM_H-ED_HSCROLL_H;
}
static int CharsPerRow(void){
  RECT rc;
  GetClientRect(E.hwnd,&rc);
  int w=rc.right-ED_GUTTER_W-ED_SCROLL_W-8;
  if(E.charW<=0) return 80;
  int v=w/E.charW;
  if(v<10) v=10;
  return v;
}
static int SegCountLine(int li){
  if(!E.wrap) return 1;
  Buf *t=CurBuf();
  if(li<0||li>=t->lineCount) return 1;
  int len=t->lines[li]?(int)strlen(t->lines[li]):0;
  if(len==0) return 1;
  int cpr=CharsPerRow();
  return (len+cpr-1)/cpr;
}
static int MaxScrollX(void){
  if(E.wrap) return 0;
  int mx;
  if(!E.maxLineWDirty){
    mx=E.maxLineWCache;
  }
else {
  Buf *t=CurBuf();
  HDC hdc=GetDC(E.hwnd);
  HFONT of=(HFONT)SelectObject(hdc,E.font);
  mx=0;
  for(int i=0;
  i<t->lineCount;
  i++){
    int wd=PrefixW(hdc,t->lines[i]?t->lines[i]:"",t->lines[i]?(int)strlen(t->lines[i]):0);
    if(wd>mx) mx=wd;
  }
SelectObject(hdc,of);
ReleaseDC(E.hwnd,hdc);
E.maxLineWCache=mx;
E.maxLineWDirty=0;
}
RECT rc;
GetClientRect(E.hwnd,&rc);
int vis=rc.right-ED_GUTTER_W-ED_SCROLL_W-8;
int m=mx-vis;
if(m<0) m=0;
return m;
}
static void ClampScrollX(void){
  Buf *t=CurBuf();
  int m=MaxScrollX();
  if(t->scrollX>m) t->scrollX=m;
  if(t->scrollX<0) t->scrollX=0;
}
static int BottomBarTop(void){
  RECT rc;
  GetClientRect(E.hwnd,&rc);
  return rc.bottom-ED_STATUS_H-ED_BOTTOM_H;
}
static int ButtonAt(int x,int y){
  RECT rc;
  GetClientRect(E.hwnd,&rc);
  if(y>=0&&y<ED_HEADER_H){
    if(x>=rc.right-108&&x<rc.right-72) return 300;
    if(x>=rc.right-72&&x<rc.right-36) return 301;
    if(x>=rc.right-36&&x<rc.right) return 302;
    return 303;
  }
if(y>=ED_HEADER_H&&y<ED_HEADER_H+ED_TABBAR_H){
  int idx=(x-4)/ED_TAB_W;
  if(idx>=0&&idx<E.tabCount) return 100+idx;
  if(idx==E.tabCount) return 200;
}
if(y>=HScrollTop()&&y<BottomBarTop()){
  return 400;
}
if(y>=BottomBarTop()&&y<BottomBarTop()+ED_BOTTOM_H){
  int idx=(x-8)/84;
  if(idx>=0&&idx<4&&(x-8)%84<76) return idx;
  return -2;
}
return -1;
}
static void DeleteSel(void){
  Buf *t=CurBuf();
  if(!t->selActive) return;
  int l1=t->selL1,c1=t->selC1,l2=t->selL2,c2=t->selC2;
  if(l1>l2||(l1==l2&&c1>c2)){
    int tmp=l1;
    l1=l2;
    l2=tmp;
    tmp=c1;
    c1=c2;
    c2=tmp;
  }
Buf_AllocLine(t,l1);
Buf_AllocLine(t,l2);
if(l1==l2){
  char *lp=t->lines[l1];
  int len=(int)strlen(lp);
  if(c1<0)c1=0;
  if(c2>len)c2=len;
  if(c2>c1) memmove(lp+c1,lp+c2,len-c2+1);
  t->caretLine=l1;
  t->caretCol=c1;
}
else {
  char tail[ED_MAX_LINE];
  tail[0]=0;
  if(c2<(int)strlen(t->lines[l2])) strcpy(tail,t->lines[l2]+c2);
  t->lines[l1][c1]=0;
  strcat(t->lines[l1],tail);
  for(int i=l1+1;
  i<=l2;
  i++){
    if(t->lines[i]){
      free(t->lines[i]);
      t->lines[i]=NULL;
    }
}
int del=l2-l1;
for(int i=l1+1;
i+del<t->lineCount;
i++) t->lines[i]=t->lines[i+del];
for(int i=t->lineCount-del;
i<t->lineCount;
i++) t->lines[i]=NULL;
t->lineCount-=del;
t->caretLine=l1;
t->caretCol=c1;
}
t->selActive=0;
t->dirty=1;
TouchEdit();
}
static void InsertUtf8(const char *bytes,int n){
  if(CurBuf()->selActive) DeleteSel();
  Buf *t=CurBuf();
  Buf_AllocLine(t,t->caretLine);
  int len=(int)strlen(t->lines[t->caretLine]);
  if(len+n>=ED_MAX_LINE-5) return;
  if(t->caretCol>len) t->caretCol=len;
  memmove(&t->lines[t->caretLine][t->caretCol+n],&t->lines[t->caretLine][t->caretCol],len-t->caretCol+1);
  memcpy(&t->lines[t->caretLine][t->caretCol],bytes,n);
  t->caretCol+=n;
  t->dirty=1;
  TouchEdit();
  t->selActive=0;
}
static void InsertCharAscii(char ch){
  InsertUtf8(&ch,1);
}
static void Backspace(void){
  Buf *t=CurBuf();
  if(t->selActive){
    DeleteSel();
    return;
  }
Buf_AllocLine(t,t->caretLine);
if(t->caretCol>0){
  int c=t->caretCol-1;
  while(c>0 && ((unsigned char)t->lines[t->caretLine][c]&0xC0)==0x80) c--;
  int len=(int)strlen(t->lines[t->caretLine]);
  memmove(&t->lines[t->caretLine][c],&t->lines[t->caretLine][t->caretCol],len-t->caretCol+1);
  t->caretCol=c;
}
else if(t->caretLine>0){
  int prev=(int)strlen(t->lines[t->caretLine-1]);
  if(prev+(int)strlen(t->lines[t->caretLine])<ED_MAX_LINE-1) strcat(t->lines[t->caretLine-1],t->lines[t->caretLine]);
  free(t->lines[t->caretLine]);
  t->lines[t->caretLine]=NULL;
  for(int i=t->caretLine;
  i<t->lineCount-1;
  i++) t->lines[i]=t->lines[i+1];
  t->lineCount--;
  t->lines[t->lineCount]=NULL;
  t->caretLine--;
  t->caretCol=prev;
}
t->dirty=1;
TouchEdit();
}
static void DeleteChar(void){
  Buf *t=CurBuf();
  if(t->selActive){
    DeleteSel();
    return;
  }
Buf_AllocLine(t,t->caretLine);
int len=(int)strlen(t->lines[t->caretLine]);
if(t->caretCol>=len) return;
int n=Utf8CharLen((unsigned char)t->lines[t->caretLine][t->caretCol]);
memmove(&t->lines[t->caretLine][t->caretCol],&t->lines[t->caretLine][t->caretCol+n],len-t->caretCol-n+1);
t->dirty=1;
TouchEdit();
}
static void NewLine(void){
  Buf *t=CurBuf();
  if(t->selActive) DeleteSel();
  Buf_AllocLine(t,t->caretLine);
  if(t->lineCount>=ED_MAX_LINES-1) return;
  char indent[128]="";
  int k=0;
  while(t->lines[t->caretLine][k]==' ' && k<120){
    indent[k]=' ';
    k++;
  }
indent[k]=0;
for(int i=t->lineCount;
i>t->caretLine+1;
i--) t->lines[i]=t->lines[i-1];
t->lines[t->caretLine+1]=NULL;
Buf_AllocLine(t,t->caretLine+1);
strcpy(t->lines[t->caretLine+1],indent);
strcat(t->lines[t->caretLine+1],&t->lines[t->caretLine][t->caretCol]);
t->lines[t->caretLine][t->caretCol]=0;
t->lineCount++;
t->caretLine++;
t->caretCol=(int)strlen(indent);
t->dirty=1;
TouchEdit();
}
static void GetSelText(char *out,size_t cap){
  Buf *t=CurBuf();
  char *dst=out;
  size_t left=cap?cap-1:0;
  out[0]=0;
  if(!t->selActive){
    if(t->lines[t->caretLine]){
      size_t n=strlen(t->lines[t->caretLine]);
      if(n>left) n=left;
      memcpy(dst,t->lines[t->caretLine],n);
      dst+=n;
    }
  *dst=0;
  return;
}
int l1=t->selL1,c1=t->selC1,l2=t->selL2,c2=t->selC2;
if(l1>l2||(l1==l2&&c1>c2)){
  int tmp=l1;
  l1=l2;
  l2=tmp;
  tmp=c1;
  c1=c2;
  c2=tmp;
}
for(int li=l1;
li<=l2;
li++){
  char *line=t->lines[li];
  if(!line) continue;
  int st=(li==l1)?c1:0;
  int en=(li==l2)?c2:(int)strlen(line);
  if(st>(int)strlen(line)) st=strlen(line);
  if(en>(int)strlen(line)) en=strlen(line);
  if(en>st){
    size_t n=(size_t)(en-st);
    if(n>left) n=left;
    memcpy(dst,line+st,n);
    dst+=n;
    left-=n;
  }
if(li<l2 && left>=2){
  *dst++='\r';
  *dst++='\n';
  left-=2;
}
}
*dst=0;
}
static void CopySel(void){
  Buf *t=CurBuf();
  size_t need=0;
  if(!t->selActive){
    need=t->lines[t->caretLine]?strlen(t->lines[t->caretLine]):0;
  }
else {
  int l1=t->selL1,c1=t->selC1,l2=t->selL2,c2=t->selC2;
  if(l1>l2||(l1==l2&&c1>c2)){
    int tmp=l1;
    l1=l2;
    l2=tmp;
    tmp=c1;
    c1=c2;
    c2=tmp;
  }
for(int li=l1;
li<=l2;
li++){
  char *line=t->lines[li];
  if(!line) continue;
  int st=(li==l1)?c1:0;
  int en=(li==l2)?c2:(int)strlen(line);
  if(st>(int)strlen(line)) st=strlen(line);
  if(en>(int)strlen(line)) en=strlen(line);
  if(en>st) need+=(size_t)(en-st);
  if(li<l2) need+=2;
}
}
char *buf=(char*)malloc(need+1);
if(!buf) return;
GetSelText(buf,need+1);
if(!OpenClipboard(E.hwnd)){
  free(buf);
  return;
}
EmptyClipboard();
HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,need+1);
if(h){
  char *pp=(char*)GlobalLock(h);
  memcpy(pp,buf,need+1);
  GlobalUnlock(h);
  SetClipboardData(CF_TEXT,h);
}
CloseClipboard();
free(buf);
}
static void PasteClip(void){
  if(CurBuf()->selActive){
    PushUndo();
    DeleteSel();
  }
if(!OpenClipboard(E.hwnd)) return;
HANDLE h=GetClipboardData(CF_TEXT);
if(!h){
  CloseClipboard();
  return;
}
char *txt=(char*)GlobalLock(h);
if(txt){
  for(char *p=txt;
  *p;
  p++){
    if(*p=='\r') continue;
    if(*p=='\n') NewLine();
    else {
      char b[4];
      int n=Utf8CharLen((unsigned char)*p);
      if(n>1){
        if((int)strlen(p)<n) n=1;
        memcpy(b,p,n);
        InsertUtf8(b,n);
        p+=n-1;
      }
    else InsertCharAscii(*p);
  }
}
}
GlobalUnlock(h);
CloseClipboard();
UpdateStatus();
}
static void CutSel(void){
  Buf *t=CurBuf();
  if(!t->selActive) return;
  CopySel();
  PushUndo();
  DeleteSel();
}
static void MoveCaret(int dl,int dc){
  Buf *t=CurBuf();
  int nl=t->caretLine+dl;
  if(nl<0) nl=0;
  if(nl>=t->lineCount) nl=t->lineCount-1;
  t->caretLine=nl;
  if(dc!=0){
    int nc=t->caretCol+dc;
    if(nc<0) nc=0;
    int len=(int)strlen(t->lines[t->caretLine]);
    if(nc>len) nc=len;
    t->caretCol=nc;
  }
else {
  int len=(int)strlen(t->lines[t->caretLine]);
  if(t->caretCol>len) t->caretCol=len;
}
t->selActive=0;
EnsureCaretVisible();
UpdateStatus();
}
static void EnsureCaretVisible(void){
  Buf *t=CurBuf();
  if(!E.wrap){
    RECT rc;
    GetClientRect(E.hwnd,&rc);
    int visW=rc.right-ED_GUTTER_W-ED_SCROLL_W-8;
    HDC hdc=GetDC(E.hwnd);
    HFONT of=(HFONT)SelectObject(hdc,E.font);
    int cxp=PrefixW(hdc,t->lines[t->caretLine]?t->lines[t->caretLine]:"",t->caretCol);
    SelectObject(hdc,of);
    ReleaseDC(E.hwnd,hdc);
    if(cxp<t->scrollX) t->scrollX=cxp;
    if(cxp>t->scrollX+visW-E.charW) t->scrollX=cxp-visW+E.charW;
    ClampScrollX();
  }
if(t->caretLine<t->scrollY) t->scrollY=t->caretLine;
int vis=VisibleLines();
if(t->caretLine>=t->scrollY+vis) t->scrollY=t->caretLine-vis+1;
ClampScroll();
}
static COLORREF C_Bg(void){
  return E.dark?RGB(30,30,30):RGB(255,255,255);
}
static COLORREF C_Fg(void){
  return E.dark?RGB(212,212,212):RGB(30,30,30);
}
static COLORREF C_TabBar(void){
  return E.dark?RGB(37,37,38):RGB(230,230,230);
}
static COLORREF C_Tab(void){
  return E.dark?RGB(45,45,46):RGB(220,220,220);
}
static COLORREF C_TabActive(void){
  return E.dark?RGB(30,30,30):RGB(255,255,255);
}
static COLORREF C_Gutter(void){
  return E.dark?RGB(25,25,25):RGB(245,245,245);
}
static COLORREF C_Accent(void){
  return RGB(0,122,204);
}
static int VisibleLines(void){
  RECT rc;
  GetClientRect(E.hwnd,&rc);
  int h=ContentBottom()-ContentTop();
  int v=h/(E.lineH>0?E.lineH:20);
  if(v<1) v=1;
  return v;
}
static void ClampScroll(void){
  Buf *t=CurBuf();
  int vis=VisibleLines();
  int totalLines=t->lineCount;
  if(E.hexMode){
    char *a=Buf_Join(t);
    size_t tot=strlen(a);
    free(a);
    totalLines=tot? (int)((tot+15)/16):1;
  }
int mx=totalLines-vis;
if(mx<0) mx=0;
if(t->scrollY>mx) t->scrollY=mx;
if(t->scrollY<0) t->scrollY=0;
}
static void ApplyFont(void){
  E.maxLineWDirty=1;
  if(E.fontSize<ED_FONT_MIN) E.fontSize=ED_FONT_MIN;
  if(E.fontSize>ED_FONT_MAX) E.fontSize=ED_FONT_MAX;
  if(E.font) DeleteObject(E.font);
  if(E.fontSmall) DeleteObject(E.fontSmall);
  HDC tmp=GetDC(NULL);
  int dpi=GetDeviceCaps(tmp,LOGPIXELSY);
  ReleaseDC(NULL,tmp);
  int h=-MulDiv(E.fontSize,dpi,72);
  if(h==0) h=-14;
  E.font=CreateFontA(h,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,FIXED_PITCH|FF_MODERN,"Consolas");
  E.fontSmall=CreateFontA(-MulDiv(13,dpi,72),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH|FF_SWISS,"Segoe UI");
  HDC hdc=GetDC(E.hwnd);
  if(hdc){
    HFONT old=(HFONT)SelectObject(hdc,E.font);
    TEXTMETRIC tm;
    GetTextMetrics(hdc,&tm);
    E.lineH=tm.tmHeight+4;
    E.charW=tm.tmAveCharWidth;
    {
      wchar_t mw[2]=L"M";
      SIZE szM={
        0
      }
    ;
    if(GetTextExtentPoint32W(hdc,mw,1,&szM)&&szM.cx>0) E.charW=szM.cx;
  }
if(E.charW<5) E.charW=8;
SelectObject(hdc,old);
ReleaseDC(E.hwnd,hdc);
}
}
static void UpdateStatus(void){
  Buf *t=CurBuf();
  const char *name="Untitled";
  if(t->file[0]){
    const char *b=strrchr(t->file,'\\');
    if(!b) b=strrchr(t->file,'/');
    name=b?b+1:t->file;
  }
const char *ext="Text";
if(t->file[0]){
  const char *d=strrchr(t->file,'.');
  if(d) ext=d+1;
}
snprintf(E.status,sizeof(E.status),"  %s%s   |   Ln %d, Col %d   |   %d lines   |   %s   |   UTF-8   |   Zoom %d   |   Wrap %s   |   Find %d/%d   |   %s",name,t->dirty?" *":"",t->caretLine+1,t->caretCol+1,t->lineCount,ext,E.fontSize,E.wrap?"ON":"OFF",E.findCur,E.findTotal,EncName(E.encoding));
if(E.hwnd) InvalidateRect(E.hwnd,NULL,FALSE);
}
static void Editor_Init(void){
  memset(&E,0,sizeof(E));
  E.tabCount=1;
  E.curTab=0;
  E.fontSize=14;
  E.dark=1;
  E.wrap=0;
  E.maxLineWDirty=1;
  E.synDirty=1;
  E.hoverLine=-1;
  E.hoverBtn=-1;
  E.hoverTab=-1;
  E.hoverClose=-1;
  E.hoverHdr=-1;
  for(int i=0;
  i<ED_MAX_TABS;
  i++) Buf_Init(&E.tabs[i].buf);
  strcpy(E.tabs[0].buf.lines[0],"// MiEit-Sample - Sample Win32 Text Editor");
}
static int IsInSel(Buf *t,int line,int col){
  if(!t->selActive) return 0;
  int l1=t->selL1,c1=t->selC1,l2=t->selL2,c2=t->selC2;
  if(l1>l2||(l1==l2&&c1>c2)){
    int tmp=l1;
    l1=l2;
    l2=tmp;
    tmp=c1;
    c1=c2;
    c2=tmp;
  }
if(line<l1||line>l2) return 0;
if(line==l1&&col<c1) return 0;
if(line==l2&&col>=c2) return 0;
return 1;
}
static void DrawAscii(HDC hdc,int x,int y,const char *s,int n){
  if(n>0) TextOutA(hdc,x,y,s,n);
}
static void CaretFromXY(int x,int y,int *outLine,int *outCol){
  Buf *t=CurBuf();
  int line;
  if(E.wrap){
    int targetRow=(y-ContentTop())/E.lineH;
    int acc=0;
    line=t->scrollY;
    int seg=0;
    while(line<t->lineCount){
      int sc=SegCountLine(line);
      if(targetRow<acc+sc){
        seg=targetRow-acc;
        break;
      }
    acc+=sc;
    line++;
  }
if(line>=t->lineCount){
  line=t->lineCount-1;
  seg=SegCountLine(line)-1;
  if(seg<0) seg=0;
}
int cpr=CharsPerRow();
int segStart=seg*cpr;
int targetX2=x-ED_GUTTER_W;
if(targetX2<0) targetX2=0;
HDC hdc2=GetDC(E.hwnd);
SelectObject(hdc2,E.font);
char *ln2=t->lines[line];
int cx2=0,col=segStart;
while(ln2&&ln2[col]){
  int bl2=Utf8CharLen((unsigned char)ln2[col]);
  char tmp3[8];
  memcpy(tmp3,&ln2[col],bl2);
  tmp3[bl2]=0;
  wchar_t ww2[8];
  int wn3=Utf8ToWide(tmp3,ww2,8);
  SIZE sz3={
    0
  }
;
if(wn3>0) GetTextExtentPoint32W(hdc2,ww2,wn3,&sz3);
int w3=sz3.cx>0?sz3.cx:E.charW;
if(cx2+w3/2>targetX2) break;
if(col-segStart>=cpr) break;
cx2+=w3;
col+=bl2;
}
ReleaseDC(E.hwnd,hdc2);
int len=t->lines[line]?(int)strlen(t->lines[line]):0;
if(col>len) col=len;
*outLine=line;
*outCol=col;
return;
}
line=t->scrollY+(y-ContentTop())/E.lineH;
if(line<0) line=0;
if(line>=t->lineCount) line=t->lineCount-1;
*outLine=line;
char *ln=t->lines[line];
int targetX=x-ED_GUTTER_W+CurBuf()->scrollX;
if(targetX<0) targetX=0;
HDC hdc=GetDC(E.hwnd);
SelectObject(hdc,E.font);
int cx=0,col=0;
while(ln&&ln[col]){
  int bl=Utf8CharLen((unsigned char)ln[col]);
  char tmp[8];
  memcpy(tmp,&ln[col],bl);
  tmp[bl]=0;
  wchar_t ww[8];
  int wn=Utf8ToWide(tmp,ww,8);
  SIZE sz={
    0
  }
;
if(wn>0) GetTextExtentPoint32W(hdc,ww,wn,&sz);
int w2=sz.cx>0?sz.cx:E.charW;
if(cx+w2/2>targetX) break;
cx+=w2;
col+=bl;
}
ReleaseDC(E.hwnd,hdc);
*outCol=col;
}
static void SelectAll(void){
  Buf *t=CurBuf();
  t->selActive=1;
  t->selL1=0;
  t->selC1=0;
  t->selL2=t->lineCount-1;
  t->selC2=(int)strlen(t->lines[t->lineCount-1]);
  t->caretLine=t->selL2;
  t->caretCol=t->selC2;
  EnsureCaretVisible();
  UpdateStatus();
}
static void ShowContextMenu(int sx,int sy){
  HMENU m=CreatePopupMenu();
  AppendMenuA(m,MF_STRING,IDM_CTX_COPY,"Copy");
  AppendMenuA(m,MF_STRING,IDM_CTX_CUT,"Cut");
  AppendMenuA(m,MF_STRING,IDM_CTX_PASTE,"Paste");
  AppendMenuA(m,MF_SEPARATOR,0,NULL);
  AppendMenuA(m,MF_STRING,IDM_CTX_SELECTALL,"Select All");
  int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_LEFTALIGN|TPM_RIGHTBUTTON,sx,sy,0,E.hwnd,NULL);
  DestroyMenu(m);
  if(cmd) SendMessage(E.hwnd,WM_COMMAND,cmd,0);
}
static void DrawLineSeg(HDC hdc,int li,int y,int seg){
  if(seg==0){
    DrawLine(hdc,li,y);
    return;
  }
Buf *t=CurBuf();
char *s=t->lines[li];
if(!s) return;
int cpr=CharsPerRow();
int st=seg*cpr;
int len=(int)strlen(s);
if(st>=len) return;
int en=st+cpr;
if(en>len) en=len;
{
  int slen=len;
  if(t->selActive){
    int l1=t->selL1,c1=t->selC1,l2=t->selL2,c2=t->selC2;
    if(l1>l2||(l1==l2&&c1>c2)){
      int tmp=l1;
      l1=l2;
      l2=tmp;
      tmp=c1;
      c1=c2;
      c2=tmp;
    }
  if(li>=l1&&li<=l2){
    int sst=(li==l1)?c1:0;
    int een=(li==l2)?c2:slen;
    if(sst<st) sst=st;
    if(een>en) een=en;
    if(een>sst){
      int x1=ED_GUTTER_W+PrefixW(hdc,s+st,sst-st);
      int x2=ED_GUTTER_W+PrefixW(hdc,s+st,een-st);
      HBRUSH br=CreateSolidBrush(RGB(38,79,120));
      RECT r={
        x1,y,x2,y+E.lineH
      }
    ;
    FillRect(hdc,&r,br);
    DeleteObject(br);
  }
}
}
}
char tmp[ED_MAX_LINE];
int n=en-st;
if(n>=ED_MAX_LINE) n=ED_MAX_LINE-1;
memcpy(tmp,s+st,n);
tmp[n]=0;
SetTextColor(hdc,C_Fg());
SetBkMode(hdc,TRANSPARENT);
SelectObject(hdc,E.font);
wchar_t w[ED_MAX_LINE];
int wn=Utf8ToWide(tmp,w,ED_MAX_LINE);
if(wn>0) TextOutW(hdc,ED_GUTTER_W,y+2,w,wn);
}
static void ShowToolsMenu(int sx,int sy){
  HMENU m=CreatePopupMenu();
  AppendMenuA(m,MF_STRING,IDM_FIND,"Find...  Ctrl+F");
  AppendMenuA(m,MF_STRING,IDM_HEX,E.hexMode?"Hex View: ON (click to turn OFF)":"Hex View: OFF (click to turn ON)");
  AppendMenuA(m,MF_SEPARATOR,0,NULL);
  AppendMenuA(m,MF_STRING,IDM_DARK,E.dark?"Dark Mode: ON":"Dark Mode: OFF");
  AppendMenuA(m,MF_STRING,IDM_ZOOMIN,"Zoom In  Ctrl++");
  AppendMenuA(m,MF_STRING,IDM_ZOOMOUT,"Zoom Out  Ctrl+-");
  AppendMenuA(m,MF_SEPARATOR,0,NULL);
  AppendMenuA(m,MF_STRING,IDM_WRAP,E.wrap?"Wrap: ON (click to turn OFF)":"Wrap: OFF (click to turn ON)");
  AppendMenuA(m,MF_SEPARATOR,0,NULL);
  AppendMenuA(m,MF_SEPARATOR,0,NULL);
  AppendMenuA(m,MF_STRING,IDM_ENC_UTF8,E.encoding==0?"Encoding: UTF-8  [ON]":"Encoding: UTF-8");
  AppendMenuA(m,MF_STRING,IDM_ENC_1256,E.encoding==1?"Encoding: Arabic 1256  [ON]":"Encoding: Arabic 1256");
  AppendMenuA(m,MF_STRING,IDM_ENC_1252,E.encoding==2?"Encoding: Western 1252  [ON]":"Encoding: Western 1252");
  AppendMenuA(m,MF_STRING,IDM_ENC_UTF16,E.encoding==3?"Encoding: UTF-16 LE  [ON]":"Encoding: UTF-16 LE");
  AppendMenuA(m,MF_SEPARATOR,0,NULL);
  AppendMenuA(m,MF_STRING,IDM_STATS,"File Info");
  AppendMenuA(m,MF_STRING,IDM_UNDO,"Undo  Ctrl+Z");
  int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_LEFTALIGN|TPM_RIGHTBUTTON,sx,sy,0,E.hwnd,NULL);
  DestroyMenu(m);
  if(cmd) SendMessage(E.hwnd,WM_COMMAND,cmd,0);
}
static void DrawSelBg(HDC hdc,int li,int y,const char *s){
  Buf *t=CurBuf();
  if(!t->selActive) return;
  int len=(int)strlen(s);
  int l1=t->selL1,c1=t->selC1,l2=t->selL2,c2=t->selC2;
  if(l1>l2||(l1==l2&&c1>c2)){
    int tmp=l1;
    l1=l2;
    l2=tmp;
    tmp=c1;
    c1=c2;
    c2=tmp;
  }
if(li<l1||li>l2) return;
int st=(li==l1)?c1:0;
int en=(li==l2)?c2:len;
if(en<=st) return;
int x1=CaretX(hdc,s,st);
int x2=CaretX(hdc,s,en);
HBRUSH br=CreateSolidBrush(RGB(38,79,120));
RECT r={
  x1,y,x2,y+E.lineH
}
;
FillRect(hdc,&r,br);
DeleteObject(br);
}
#define LANG_TXT 0
#define LANG_HTML 1
#define LANG_CSS 2
#define LANG_JS 3
#define LANG_RUST 4
#define LANG_C 5
#define LANG_CPP 6
static int LangOfFile(void){
  Buf *t=CurBuf();
  const char *dot=strrchr(t->file,'.');
  if(!dot) return LANG_TXT;
  const char *e=dot+1;
  if(strcmp(e,"html")==0||strcmp(e,"htm")==0||strcmp(e,"xml")==0||strcmp(e,"xhtml")==0) return LANG_HTML;
  if(strcmp(e,"css")==0||strcmp(e,"scss")==0) return LANG_CSS;
  if(strcmp(e,"js")==0||strcmp(e,"mjs")==0||strcmp(e,"ts")==0||strcmp(e,"jsx")==0||strcmp(e,"tsx")==0) return LANG_JS;
  if(strcmp(e,"rs")==0) return LANG_RUST;
  if(strcmp(e,"c")==0||strcmp(e,"h")==0) return LANG_C;
  if(strcmp(e,"cpp")==0||strcmp(e,"cxx")==0||strcmp(e,"cc")==0||strcmp(e,"hpp")==0||strcmp(e,"hh")==0) return LANG_CPP;
  return LANG_TXT;
}
static int InList(const char *w,const char **list){
  for(int i=0;
  list[i];
  i++) if(strcmp(w,list[i])==0) return 1;
  return 0;
}
static int KwKind(int lang,const char *w){
  static const char *kwC[]={
    "if","else","for","while","do","switch","case","default","break","continue","return","goto","sizeof",NULL
  }
;
static const char *tyC[]={
  "int","char","void","float","double","long","short","unsigned","signed","struct","enum","union","typedef","const","static","volatile","extern","register","auto","_Bool",NULL
}
;
static const char *kwCPP[]={
  "if","else","for","while","do","switch","case","default","break","continue","return","goto","sizeof","class","public","private","protected","namespace","template","typename","virtual","friend","using","new","delete","this","try","catch","throw","operator","constexpr","noexcept","override","final",NULL
}
;
static const char *tyCPP[]={
  "int","char","void","float","double","long","short","unsigned","signed","struct","enum","union","typedef","const","static","volatile","extern","register","auto","bool","true","false","nullptr","wchar_t","char16_t","char32_t",NULL
}
;
static const char *kwRust[]={
  "fn","let","mut","if","else","for","while","loop","return","struct","enum","impl","pub","use","mod","const","static","break","continue","match","in","as","where","trait","type","unsafe","extern","crate","self","Self","super","ref","move","async","await","dyn","box",NULL
}
;
static const char *tyRust[]={
  "i8","i16","i32","i64","i128","isize","u8","u16","u32","u64","u128","usize","f32","f64","bool","char","str","String","Vec","Option","Result","Box","true","false",NULL
}
;
static const char *kwJS[]={
  "function","var","let","const","if","else","for","while","do","switch","case","default","break","continue","return","typeof","new","this","class","extends","import","from","export","default","try","catch","finally","throw","async","await","in","of","instanceof","void","delete","yield","super",NULL
}
;
static const char *tyJS[]={
  "true","false","null","undefined","NaN","Infinity",NULL
}
;
static const char *propCSS[]={
  "color","background","background-color","margin","margin-top","margin-bottom","margin-left","margin-right","padding","padding-top","padding-bottom","padding-left","padding-right","border","border-radius","display","flex","flex-direction","justify-content","align-items","width","height","min-width","max-width","min-height","max-height","font-size","font-family","font-weight","position","top","left","right","bottom","z-index","overflow","cursor","text-align","line-height","letter-spacing","opacity","transition","transform","box-shadow","text-decoration","list-style","gap","grid-template-columns","content","white-space","vertical-align",NULL
}
;
static const char *tagHTML[]={
  "html","head","body","div","span","p","a","img","ul","ol","li","table","tr","td","th","thead","tbody","form","input","button","select","option","textarea","label","h1","h2","h3","h4","h5","h6","header","footer","main","section","article","nav","aside","script","style","link","meta","title","br","hr","pre","code","strong","em","b","i","u","video","audio","source","canvas","svg","path","iframe","fieldset","legend","figure","figcaption","dl","dt","dd",NULL
}
;
static const char *attrHTML[]={
  "class","id","src","href","alt","title","type","value","name","placeholder","style","width","height","rel","charset","content","action","method","target","disabled","checked","selected","readonly","for","data","lang","dir","tabindex","onclick","onload","role","aria-label",NULL
}
;
if(lang==LANG_C){
  if(InList(w,kwC)) return 1;
  if(InList(w,tyC)) return 2;
  return 0;
}
if(lang==LANG_CPP){
  if(InList(w,kwCPP)) return 1;
  if(InList(w,tyCPP)) return 2;
  return 0;
}
if(lang==LANG_RUST){
  if(InList(w,kwRust)) return 1;
  if(InList(w,tyRust)) return 2;
  return 0;
}
if(lang==LANG_JS){
  if(InList(w,kwJS)) return 1;
  if(InList(w,tyJS)) return 2;
  return 0;
}
if(lang==LANG_CSS){
  if(InList(w,propCSS)) return 4;
  return 0;
}
if(lang==LANG_HTML){
  if(InList(w,tagHTML)) return 5;
  if(InList(w,attrHTML)) return 6;
  return 0;
}
return 0;
}
static void RecomputeCmt(Buf *b){
  int inBlock=0;
  for(int li=0;
  li<b->lineCount;
  li++){
    b->cmt[li]=inBlock?1:0;
    char *s=b->lines[li];
    if(!s) continue;
    int lang=LangOfFile();
    int i=0,inStr=0;
    char q=0;
    while(s[i]){
      char c=s[i],nx=s[i+1];
      if(lang==LANG_HTML){
        if(!inBlock && c=='<' && nx=='!' && s[i+2]=='-' && s[i+3]=='-'){
          inBlock=1;
          i+=4;
          continue;
        }
      if(inBlock && c=='-' && nx=='-' && s[i+2]=='>'){
        inBlock=0;
        i+=3;
        continue;
      }
    i++;
    continue;
  }
if(inBlock){
  if(c=='*' && nx=='/'){
    inBlock=0;
    i+=2;
    continue;
  }
i++;
continue;
}
if(inStr){
  if(c=='\\' && nx){
    i+=2;
    continue;
  }
if(c==q) inStr=0;
i++;
continue;
}
if(c=='/' && nx=='/') break;
if(c=='/' && nx=='*'){
  inBlock=1;
  i+=2;
  continue;
}
if(c=='"' || c=='\''){
  inStr=1;
  q=c;
  i++;
  continue;
}
i++;
}
}
}
static void DrawTok(HDC hdc,int x,int y,const char *s,int st,int n,COLORREF col){
  if(n<=0) return;
  SetTextColor(hdc,col);
  DrawAscii(hdc,x,y,s+st,n);
}
#define COL_KW (E.dark?RGB(86,156,214):RGB(0,0,200))
#define COL_TYPE (E.dark?RGB(78,201,176):RGB(0,128,128))
#define COL_STR (E.dark?RGB(206,145,120):RGB(163,21,21))
#define COL_NUM (E.dark?RGB(181,206,168):RGB(9,136,90))
#define COL_CMT (E.dark?RGB(106,153,85):RGB(0,128,0))
#define COL_PRE (E.dark?RGB(197,134,192):RGB(128,0,128))
#define COL_FN (E.dark?RGB(220,220,170):RGB(121,94,38))
#define COL_PUNCT (E.dark?RGB(255,215,0):RGB(150,110,0))
#define COL_TAG (E.dark?RGB(86,156,214):RGB(0,0,200))
#define COL_ATTR (E.dark?RGB(156,220,254):RGB(0,100,180))
#define COL_PROP (E.dark?RGB(156,220,254):RGB(0,100,180))
#define COL_SEL (E.dark?RGB(255,200,120):RGB(180,120,0))
static void DrawLine(HDC hdc,int li,int y){
  Buf *t=CurBuf();
  Buf_AllocLine(t,li);
  char *s=t->lines[li];
  if(!s) return;
  char wrapBuf[ED_MAX_LINE];
  if(E.wrap){
    int cpr=CharsPerRow();
    if((int)strlen(s)>cpr){
      memcpy(wrapBuf,s,cpr);
      wrapBuf[cpr]=0;
      s=wrapBuf;
    }
}
int len=(int)strlen(s);
int xOff=E.wrap?0:t->scrollX;
if(li==t->caretLine){
  HBRUSH br=CreateSolidBrush(E.dark?RGB(45,45,55):RGB(235,242,255));
  RECT r={
    ED_GUTTER_W,y,10000,y+E.lineH
  }
;
FillRect(hdc,&r,br);
DeleteObject(br);
}
else if(li==E.hoverLine){
  HBRUSH br=CreateSolidBrush(E.dark?RGB(40,40,48):RGB(248,248,240));
  RECT r={
    ED_GUTTER_W,y,10000,y+E.lineH
  }
;
FillRect(hdc,&r,br);
DeleteObject(br);
}
DrawSelBg(hdc,li,y,s);
{
  int lvl=0;
  for(char *q=s;
  *q==' ';
  q++) lvl++;
  int levels=lvl/4;
  HPEN pen=CreatePen(PS_SOLID,1,E.dark?RGB(70,70,80):RGB(215,215,215));
  HPEN old=(HPEN)SelectObject(hdc,pen);
  for(int g=1;
  g<=levels;
  g++){
    int gx=ED_GUTTER_W-xOff+(g-1)*4*E.charW+E.charW/2;
    MoveToEx(hdc,gx,y,NULL);
    LineTo(hdc,gx,y+E.lineH);
  }
SelectObject(hdc,old);
DeleteObject(pen);
}
int matchPos=-1;
if(li==t->caretLine && t->caretCol>0 && t->caretCol<=len){
  char c=s[t->caretCol-1];
  char open=0,close=0;
  if(c=='('){
    open='(';
    close=')';
  }
if(c==')'){
  open=')';
  close='(';
}
if(c=='{'){
  open='{';
  close='}';
}
if(c=='}'){
  open='}';
  close='{';
}
if(c=='['){
  open='[';
  close=']';
}
if(c==']'){
  open=']';
  close='[';
}
if(open){
  int depth=0;
  if(open=='('||open=='{'||open=='['){
    for(int i=t->caretCol-1;
    i<len;
    i++){
      if(s[i]==open) depth++;
      if(s[i]==close){
        depth--;
        if(depth==0){
          matchPos=i;
          break;
        }
    }
}
}
else {
  for(int i=t->caretCol-1;
  i>=0;
  i--){
    if(s[i]==open) depth++;
    if(s[i]==close){
      depth--;
      if(depth==0){
        matchPos=i;
        break;
      }
  }
}
}
}
}
int lang=LangOfFile();
if(lang==LANG_TXT){
  SetTextColor(hdc,C_Fg());
  wchar_t w[ED_MAX_LINE];
  int wn=Utf8ToWide(s,w,ED_MAX_LINE);
  if(wn>0) TextOutW(hdc,ED_GUTTER_W-xOff,y+2,w,wn);
  return;
}
int x=ED_GUTTER_W-xOff,i=0;
int inBlock=t->cmt[li]?1:0;
while(i<len){
  if(i==matchPos){
    HBRUSH br=CreateSolidBrush(RGB(80,80,20));
    RECT r={
      ED_GUTTER_W-xOff+PrefixW(hdc,s,i),y,ED_GUTTER_W-xOff+PrefixW(hdc,s,i+1),y+E.lineH
    }
  ;
  FillRect(hdc,&r,br);
  DeleteObject(br);
}
if(inBlock){
  int end=-1;
  for(int j=i;
  j+1<len;
  j++) if(s[j]=='*'&&s[j+1]=='/'){
    end=j+2;
    break;
  }
if(end<0){
  DrawTok(hdc,x,y,s,i,len-i,COL_CMT);
  break;
}
DrawTok(hdc,x,y,s,i,end-i,COL_CMT);
i=end;
x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
inBlock=0;
continue;
}
if(s[i]=='/' && i+1<len && s[i+1]=='/'){
  DrawTok(hdc,x,y,s,i,len-i,COL_CMT);
  break;
}
if(s[i]=='/' && i+1<len && s[i+1]=='*'){
  int end=-1;
  for(int j=i+2;
  j+1<len;
  j++) if(s[j]=='*'&&s[j+1]=='/'){
    end=j+2;
    break;
  }
if(end<0){
  DrawTok(hdc,x,y,s,i,len-i,COL_CMT);
  break;
}
DrawTok(hdc,x,y,s,i,end-i,COL_CMT);
i=end;
x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
continue;
}
if(s[i]=='#' && (i==0 || s[i-1]==' ' || s[i-1]=='\t')){
  int j=i;
  while(j<len && s[j]!=' ' && s[j]!='\t') j++;
  DrawTok(hdc,x,y,s,i,j-i,COL_PRE);
  i=j;
  x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
  if(i<len && s[i]=='<'){
    int k=i+1;
    while(k<len && s[k]!='>') k++;
    if(k<len) k++;
    DrawTok(hdc,x,y,s,i,k-i,COL_STR);
    i=k;
    x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
  }
continue;
}
if(s[i]=='"' || (s[i]=='\'' && lang!=LANG_RUST)){
  char q=s[i];
  int j=i+1;
  while(j<len && s[j]!=q){
    if(s[j]=='\\' && j+1<len) j++;
    j++;
  }
if(j<len) j++;
DrawTok(hdc,x,y,s,i,j-i,COL_STR);
i=j;
x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
continue;
}
if(lang==LANG_RUST && s[i]=='\''){
  if(i+1<len && (isalpha((unsigned char)s[i+1])||s[i+1]=='_')){
    int j=i+1;
    while(j<len && (isalnum((unsigned char)s[j])||s[j]=='_')) j++;
    if(j<len && s[j]=='\''){
      DrawTok(hdc,x,y,s,i,j+1-i,COL_STR);
      i=j+1;
      x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
      continue;
    }
  DrawTok(hdc,x,y,s,i,j-i,COL_TYPE);
  i=j;
  x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
  continue;
}
}
if(isdigit((unsigned char)s[i]) || (s[i]=='.' && i+1<len && isdigit((unsigned char)s[i+1]))){
  int j=i;
  if(s[j]=='0' && j+1<len && (s[j+1]=='x'||s[j+1]=='X')){
    j+=2;
    while(j<len && isxdigit((unsigned char)s[j])) j++;
  }
else {
  while(j<len && (isdigit((unsigned char)s[j])||s[j]=='.'||s[j]=='e'||s[j]=='E'||s[j]=='+'||s[j]=='-')) j++;
}
DrawTok(hdc,x,y,s,i,j-i,COL_NUM);
i=j;
x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
continue;
}
if(s[i]=='`'){
  int j=i+1;
  while(j<len && s[j]!='`') j++;
  if(j<len) j++;
  DrawTok(hdc,x,y,s,i,j-i,COL_STR);
  i=j;
  x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
  continue;
}
if(isalpha((unsigned char)s[i])||s[i]=='_'){
  int j=i;
  while(j<len && (isalnum((unsigned char)s[j])||s[j]=='_')) j++;
  char w2[128];
  int wl=j-i;
  if(wl>120) wl=120;
  memcpy(w2,s+i,wl);
  w2[wl]=0;
  int kind=KwKind(lang,w2);
  if(kind==1) DrawTok(hdc,x,y,s,i,j-i,COL_KW);
  else if(kind==2) DrawTok(hdc,x,y,s,i,j-i,COL_TYPE);
  else {
    int k2=j;
    while(k2<len && (s[k2]==' '||s[k2]=='\t')) k2++;
    if(k2<len && s[k2]=='(') DrawTok(hdc,x,y,s,i,j-i,COL_FN);
    else DrawTok(hdc,x,y,s,i,j-i,C_Fg());
  }
i=j;
x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
continue;
}
if(strchr("()[]{}",s[i])){
  DrawTok(hdc,x,y,s,i,1,COL_PUNCT);
  i++;
  x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
  continue;
}
if((unsigned char)s[i]>=0x80){
  int bl=Utf8CharLen((unsigned char)s[i]);
  if(i+bl>len) bl=1;
  char tmp[8];
  memcpy(tmp,&s[i],bl);
  tmp[bl]=0;
  wchar_t ww[8];
  int wn2=Utf8ToWide(tmp,ww,8);
  SIZE sz={
    0
  }
;
if(wn2>0){
  SetTextColor(hdc,C_Fg());
  TextOutW(hdc,x,y+2,ww,wn2);
  GetTextExtentPoint32W(hdc,ww,wn2,&sz);
}
x+=sz.cx>0?sz.cx:E.charW;
i+=bl;
continue;
}
DrawTok(hdc,x,y,s,i,1,C_Fg());
i++;
x=ED_GUTTER_W-xOff+PrefixW(hdc,s,i);
}
}


static int HexVal(int c){
  if(c>='0'&&c<='9') return c-'0';
  if(c>='a'&&c<='f') return c-'a'+10;
  if(c>='A'&&c<='F') return c-'A'+10;
  return -1;
}
static void HexEnsureVisible(void){
  int row=E.hexOff/16;
  int vis=VisibleLines();
  if(row<CurBuf()->scrollY) CurBuf()->scrollY=row;
  if(row>=CurBuf()->scrollY+vis) CurBuf()->scrollY=row-vis+1;
  ClampScroll();
}
static void HexEditNibble(int v){
  char *all=Buf_Join(CurBuf());
  size_t total=strlen(all);
  if(E.hexOff<0||(size_t)E.hexOff>=total){
    free(all);
    return;
  }
unsigned char old=(unsigned char)all[E.hexOff];
unsigned char nw;
if(E.hexNibble==0) nw=(unsigned char)((v<<4)|(old&0x0F));
else nw=(unsigned char)((old&0xF0)|v);
if(nw==0){
  free(all);
  return;
}
if(E.hexNibble==0) PushUndo();
all[E.hexOff]=(char)nw;
int saveScroll=CurBuf()->scrollY;
Buf *t=CurBuf();
Buf_Split(t,all);
free(all);
t->dirty=1;
TouchEdit();
t->scrollY=saveScroll;
if(E.hexNibble==1){
  E.hexNibble=0;
  E.hexOff++;
  if((size_t)E.hexOff>total-1) E.hexOff=(int)total-1;
}
else E.hexNibble=1;
HexEnsureVisible();
UpdateStatus();
InvalidateRect(E.hwnd,NULL,FALSE);
}
static int HexByteFromCharCol(int cc){
  if(cc<10) return -1;
  int c=cc-10;
  if(c>=25) return -1;
  if(c>=25) return -1;
  int b;
  if(c<24) b=c/3;
  else b=8+(c-25)/3;
  if(b<0||b>15) return -1;
  int start=(b<8)?10+b*3:11+b*3;
  if(cc<start||cc>start+1) return -1;
  return b;
}
static void DrawHexLine(HDC hdc,int hexRow,int y){
  char *all=Buf_Join(CurBuf());
  size_t total=strlen(all);
  size_t off=(size_t)hexRow*16;
  if(off>=total && hexRow!=0){
    free(all);
    return;
  }
char line[256];
int pos=0;
pos+=snprintf(line+pos,sizeof(line)-pos,"%08X  ",(unsigned int)off);
for(int b=0;
b<16;
b++){
  if(off+b<total) pos+=snprintf(line+pos,sizeof(line)-pos,"%02X ",(unsigned char)all[off+b]);
  else pos+=snprintf(line+pos,sizeof(line)-pos,"   ");
  if(b==7) pos+=snprintf(line+pos,sizeof(line)-pos," ");
}
pos+=snprintf(line+pos,sizeof(line)-pos," |");
for(int b=0;
b<16;
b++){
  if(off+b<total){
    unsigned char c=(unsigned char)all[off+b];
    line[pos++]=(c>=32&&c<127)?(char)c:'.';
  }
else line[pos++]=' ';
}
line[pos++]='|';
line[pos]=0;
if((size_t)(hexRow*16)<= (size_t)E.hexOff && E.hexOff < hexRow*16+16){
  int col=E.hexOff-hexRow*16;
  int start=(col<8)?10+col*3:11+col*3;
  int bx=ED_GUTTER_W+4+start*E.charW;
  HBRUSH br=CreateSolidBrush(RGB(0,122,204));
  RECT r={
    bx,y,bx+2*E.charW,y+E.lineH
  }
;
FillRect(hdc,&r,br);
DeleteObject(br);
}
SetTextColor(hdc,E.dark?RGB(156,220,254):RGB(0,100,180));
DrawAscii(hdc,ED_GUTTER_W+4,y+2,line,(int)strlen(line));
free(all);
}
static int HexTotalRows(void){
  char *all=Buf_Join(CurBuf());
  size_t total=strlen(all);
  free(all);
  if(total==0) return 1;
  return (int)((total+15)/16);
}
static void DrawGutterNumbers(HDC hdc,int top,int bottom){
  Buf *t=CurBuf();
  HBRUSH gb=CreateSolidBrush(C_Gutter());
  RECT gr={
    0,top,ED_GUTTER_W,bottom
  }
;
FillRect(hdc,&gr,gb);
DeleteObject(gb);
HPEN sep=CreatePen(PS_SOLID,1,E.dark?RGB(60,60,60):RGB(200,200,200));
HPEN oldPen=(HPEN)SelectObject(hdc,sep);
MoveToEx(hdc,ED_GUTTER_W-1,top,NULL);
LineTo(hdc,ED_GUTTER_W-1,bottom);
SelectObject(hdc,oldPen);
DeleteObject(sep);
SetBkMode(hdc,TRANSPARENT);
SelectObject(hdc,E.font);
int vy=top;
int li=t->scrollY;
while(li<t->lineCount && vy<bottom){
  int sc=SegCountLine(li);
  if(li==t->caretLine){
    HBRUSH cb=CreateSolidBrush(E.dark?RGB(50,50,60):RGB(225,235,250));
    RECT cr={
      0,vy,ED_GUTTER_W-1,vy+E.lineH
    }
  ;
  FillRect(hdc,&cr,cb);
  DeleteObject(cb);
}
char num[32];
snprintf(num,sizeof(num),"%d",li+1);
int nl=(int)strlen(num);
if(li==t->caretLine) SetTextColor(hdc,E.dark?RGB(220,220,220):RGB(20,20,20));
else SetTextColor(hdc,E.dark?RGB(130,130,130):RGB(140,140,140));
DrawAscii(hdc,ED_GUTTER_W-6-nl*E.charW,vy+2,num,nl);
vy+=sc*E.lineH;
li++;
}
}
static void DoPaint(HWND hwnd){
  PAINTSTRUCT ps;
  HDC orig=BeginPaint(hwnd,&ps);
  RECT rc;
  GetClientRect(hwnd,&rc);
  HDC hdc=CreateCompatibleDC(orig);
  HBITMAP bmp=CreateCompatibleBitmap(orig,rc.right>0?rc.right:1,rc.bottom>0?rc.bottom:1);
  HBITMAP oldBmp=(HBITMAP)SelectObject(hdc,bmp);
  int contentTop=ContentTop(), clientH=ContentBottom();
  Buf *t=CurBuf();
  HBRUSH bg=CreateSolidBrush(C_Bg());
  FillRect(hdc,&rc,bg);
  DeleteObject(bg);
  SelectObject(hdc,E.fontSmall);
  SetBkMode(hdc,TRANSPARENT);
  HBRUSH hb=CreateSolidBrush(E.dark?RGB(22,22,24):RGB(235,235,235));
  RECT hr={
    0,0,rc.right,ED_HEADER_H
  }
;
FillRect(hdc,&hr,hb);
DeleteObject(hb);
SetTextColor(hdc,C_Fg());
DrawAscii(hdc,10,5,"MiEit-Sample",11);
SetTextColor(hdc,RGB(150,150,150));
DrawAscii(hdc,92,5,"- HI I khalid lol  |  *_* ",32);
{
  const char *hb2[]={
    "-","[]","X"
  }
;
for(int hi2=0;
hi2<3;
hi2++){
  int bx=rc.right-108+hi2*36;
  int hov=(E.hoverHdr==300+hi2);
  HBRUSH b2=CreateSolidBrush(hov?(hi2==2?RGB(220,60,60):RGB(0,122,204)):(E.dark?RGB(22,22,24):RGB(235,235,235)));
  RECT rr={
    bx,0,bx+36,ED_HEADER_H
  }
;
FillRect(hdc,&rr,b2);
DeleteObject(b2);
SetTextColor(hdc,hov?RGB(255,255,255):C_Fg());
DrawAscii(hdc,bx+13,5,hb2[hi2],(int)strlen(hb2[hi2]));
}
}
HBRUSH tbb=CreateSolidBrush(C_TabBar());
RECT tbr2={
  0,ED_HEADER_H,rc.right,contentTop
}
;
FillRect(hdc,&tbr2,tbb);
DeleteObject(tbb);
for(int i=0;
i<E.tabCount;
i++){
  int tx=4+i*ED_TAB_W;
  int active=(i==E.curTab);
  HBRUSH b=CreateSolidBrush(active?C_TabActive():(E.hoverTab==i?RGB(0,122,204):C_Tab()));
  RECT tr={
    tx,ED_HEADER_H+2,tx+ED_TAB_W-2,contentTop-1
  }
;
FillRect(hdc,&tr,b);
DeleteObject(b);
if(active){
  HBRUSH acc=CreateSolidBrush(C_Accent());
  RECT ar={
    tx,ED_HEADER_H+2,tx+ED_TAB_W-2,ED_HEADER_H+4
  }
;
FillRect(hdc,&ar,acc);
DeleteObject(acc);
}
Buf *bt=&E.tabs[i].buf;
const char *name="Untitled";
if(bt->file[0]){
  const char *bs=strrchr(bt->file,'\\');
  if(!bs) bs=strrchr(bt->file,'/');
  name=bs?bs+1:bt->file;
}
char tname[64];
strncpy(tname,name,63);
tname[63]=0;
if((int)strlen(tname)>13){
  tname[10]='.';
  tname[11]='.';
  tname[12]='.';
  tname[13]=0;
}
char label[80];
snprintf(label,sizeof(label),"%s%s",tname,bt->dirty?" *":"");
SetTextColor(hdc,C_Fg());
DrawAscii(hdc,tx+10,ED_HEADER_H+9,label,(int)strlen(label));
  {
    HBRUSH cb=CreateSolidBrush(E.hoverClose==i?RGB(220,60,60):(active?C_TabActive():C_Tab()));
    RECT cr={tx+ED_TAB_W-22,ED_HEADER_H+5,tx+ED_TAB_W-4,ED_HEADER_H+23};
    FillRect(hdc,&cr,cb);
    DeleteObject(cb);
    SetTextColor(hdc,E.hoverClose==i?RGB(255,255,255):RGB(160,160,160));
    DrawAscii(hdc,tx+ED_TAB_W-16,ED_HEADER_H+9,"X",1);
  }
}
if(E.tabCount<ED_MAX_TABS){
  int tx=4+E.tabCount*ED_TAB_W;
  HBRUSH b=CreateSolidBrush(E.dark?RGB(60,60,60):RGB(200,200,200));
  RECT tr={
    tx,ED_HEADER_H+2,tx+30,contentTop-1
  }
;
FillRect(hdc,&tr,b);
DeleteObject(b);
SetTextColor(hdc,C_Fg());
DrawAscii(hdc,tx+10,ED_HEADER_H+9,"+",1);
}
DrawGutterNumbers(hdc,contentTop,clientH);
SelectObject(hdc,E.font);
SetBkMode(hdc,TRANSPARENT);
if(E.hexMode){
  int row=t->scrollY;
  int y=contentTop;
  while(y<clientH){
    DrawHexLine(hdc,row,y);
    y+=E.lineH;
    row++;
  }
}
else if(E.wrap){
  int y=contentTop;
  int li=t->scrollY;
  while(li<t->lineCount && y<clientH){
    int sc=SegCountLine(li);
    for(int seg=0;
    seg<sc;
    seg++){
      if(y>=clientH) break;
      DrawLineSeg(hdc,li,y,seg);
      y+=E.lineH;
    }
  li++;
}
}
else {
  int y=contentTop;
  int li=t->scrollY;
  while(li<t->lineCount && y<clientH){
    DrawLine(hdc,li,y);
    y+=E.lineH;
    li++;
  }
if(GetFocus()==hwnd){
  int cx=CaretX(hdc,t->lines[t->caretLine],t->caretCol);
  HBRUSH cb=CreateSolidBrush(C_Fg());
  RECT cr={
    cx,contentTop+(t->caretLine-t->scrollY)*E.lineH,cx+2,contentTop+(t->caretLine-t->scrollY)*E.lineH+E.lineH
  }
;
FillRect(hdc,&cr,cb);
DeleteObject(cb);
}
}
{
  int sbX=rc.right-ED_SCROLL_W;
  int sbTop=contentTop;
  int sbH=clientH-contentTop;
  if(sbH<20) sbH=20;
  HBRUSH trackBrush=CreateSolidBrush(E.dark?RGB(45,45,45):RGB(235,235,235));
  RECT trackRect={
    sbX,sbTop,rc.right,clientH
  }
;
FillRect(hdc,&trackRect,trackBrush);
DeleteObject(trackBrush);
int total=t->lineCount>0?t->lineCount:1;
int vis2=VisibleLines();
if(vis2<1) vis2=1;
int thumbH=sbH*vis2/total;
if(thumbH<30) thumbH=30;
if(thumbH>sbH) thumbH=sbH;
int maxS=total-vis2;
if(maxS<0) maxS=0;
int thumbY=sbTop+(maxS>0?t->scrollY*(sbH-thumbH)/maxS:0);
HBRUSH th=CreateSolidBrush(E.scrollDrag?RGB(0,100,190):(E.dark?RGB(100,100,110):RGB(180,180,180)));
RECT thr={
  sbX+2,thumbY,sbX+12,thumbY+thumbH
}
;
FillRect(hdc,&thr,th);
DeleteObject(th);
SetTextColor(hdc,E.dark?RGB(200,200,200):RGB(100,100,100));
DrawAscii(hdc,sbX+3,sbTop+2,"^",1);
DrawAscii(hdc,sbX+3,clientH-14,"v",1);
}
{
  int hsTop=HScrollTop();
  HBRUSH hsb=CreateSolidBrush(E.dark?RGB(40,40,40):RGB(240,240,240));
  RECT hsr={
    0,hsTop,rc.right,BottomBarTop()
  }
;
FillRect(hdc,&hsr,hsb);
DeleteObject(hsb);
if(E.wrap){
  SetTextColor(hdc,RGB(150,150,150));
  SelectObject(hdc,E.fontSmall);
  DrawAscii(hdc,8,hsTop+2,"Wrap ON - horizontal scroll off",31);
}
else {
  int mx=MaxScrollX();
  int trackX=ED_GUTTER_W, trackW=rc.right-ED_SCROLL_W-ED_GUTTER_W-8;
  if(trackW<40) trackW=40;
  int thumbW=trackW/3;
  if(thumbW<30) thumbW=30;
  if(thumbW>trackW) thumbW=trackW;
  int thumbX=trackX+(mx>0?t->scrollX*(trackW-thumbW)/mx:0);
  HBRUSH thb=CreateSolidBrush(E.hScrollDrag?RGB(0,100,190):(E.dark?RGB(100,100,110):RGB(180,180,180)));
  RECT thr2={
    thumbX,hsTop+2,thumbX+thumbW,BottomBarTop()-2
  }
;
FillRect(hdc,&thr2,thb);
DeleteObject(thb);
SetTextColor(hdc,E.dark?RGB(200,200,200):RGB(100,100,100));
SelectObject(hdc,E.fontSmall);
DrawAscii(hdc,8,hsTop+2,"<",1);
DrawAscii(hdc,rc.right-ED_SCROLL_W-10,hsTop+2,">",1);
}
}
HBRUSH bb=CreateSolidBrush(C_TabBar());
RECT bbr={
  0,BottomBarTop(),rc.right,BottomBarTop()+ED_BOTTOM_H
}
;
FillRect(hdc,&bbr,bb);
DeleteObject(bb);
SelectObject(hdc,E.fontSmall);
const char *tools[]={
  "New","Open","Save","Tools"
}
;
for(int i=0;
i<4;
i++){
  int tx=8+i*84;
  int hov=(E.hoverBtn==i);
  HBRUSH b=CreateSolidBrush(hov?RGB(0,122,204):(E.dark?RGB(60,60,60):RGB(255,255,255)));
  RECT r={
    tx,BottomBarTop()+5,tx+76,BottomBarTop()+ED_BOTTOM_H-5
  }
;
FillRect(hdc,&r,b);
DeleteObject(b);
SetTextColor(hdc,hov?RGB(255,255,255):C_Fg());
DrawAscii(hdc,tx+8,BottomBarTop()+12,tools[i],(int)strlen(tools[i]));
}
SetTextColor(hdc,RGB(150,150,150));
DrawAscii(hdc,8+4*84,BottomBarTop()+12,"Tools = Find / Hex / Dark / Zoom / Wrap",42);
HBRUSH sbg=CreateSolidBrush(C_Accent());
RECT sr={
  0,rc.bottom-ED_STATUS_H,rc.right,rc.bottom
}
;
FillRect(hdc,&sr,sbg);
DeleteObject(sbg);
SelectObject(hdc,E.fontSmall);
SetTextColor(hdc,RGB(255,255,255));
DrawAscii(hdc,5,rc.bottom-ED_STATUS_H+3,E.status,(int)strlen(E.status));
BitBlt(orig,0,0,rc.right,rc.bottom,hdc,0,0,SRCCOPY);
SelectObject(hdc,oldBmp);
DeleteObject(bmp);
DeleteDC(hdc);
EndPaint(hwnd,&ps);
}
static const char* EncName(int e){
  if(e==1) return "Arabic 1256";
  if(e==2) return "Western 1252";
  if(e==3) return "UTF-16 LE";
  return "UTF-8";
}
static int EncCP(int e){
  if(e==1) return 1256;
  if(e==2) return 1252;
  return CP_UTF8;
}
static char* WideToUtf8Alloc(const wchar_t *w,int wl){
  if(wl<0) wl=(int)wcslen(w);
  int need=WideCharToMultiByte(CP_UTF8,0,w,wl,NULL,0,NULL,NULL);
  if(need<=0) need=1;
  char *u=(char*)malloc(need+2);
  WideCharToMultiByte(CP_UTF8,0,w,wl,u,need,NULL,NULL);
  u[need]=0;
  return u;
}
static char* ReadFileEncoded(const char *pathA,int enc){
  wchar_t wp[MAX_PATH];
  MultiByteToWideChar(CP_UTF8,0,pathA,-1,wp,MAX_PATH);
  FILE *f=_wfopen(wp,L"rb");
  if(!f) return NULL;
  fseek(f,0,SEEK_END);
  long sz=ftell(f);
  fseek(f,0,SEEK_SET);
  char *raw=(char*)malloc(sz+4);
  size_t rd=fread(raw,1,sz,f);
  fclose(f);
  raw[rd]=0;
  if(enc==3){
    if(rd>=2&&(unsigned char)raw[0]==0xFF&&(unsigned char)raw[1]==0xFE){
      char *u=WideToUtf8Alloc((wchar_t*)(raw+2),(int)((rd-2)/2));
      free(raw);
      return u;
    }
  if(rd>=2&&(unsigned char)raw[0]==0xFE&&(unsigned char)raw[1]==0xFF){
    int wl=(int)((rd-2)/2);
    wchar_t *w=(wchar_t*)malloc((wl+1)*sizeof(wchar_t));
    for(int i=0;
    i<wl;
    i++) w[i]=(wchar_t)(((unsigned char)raw[2+i*2]<<8)|(unsigned char)raw[2+i*2+1]);
    w[wl]=0;
    char *u=WideToUtf8Alloc(w,wl);
    free(w);
    free(raw);
    return u;
  }
char *u=WideToUtf8Alloc((wchar_t*)raw,(int)(rd/2));
free(raw);
return u;
}
char *pp=raw;
if(rd>=3&&(unsigned char)pp[0]==0xEF&&(unsigned char)pp[1]==0xBB&&(unsigned char)pp[2]==0xBF) pp+=3;
if(enc==1||enc==2){
  int cp=EncCP(enc);
  int need=MultiByteToWideChar(cp,0,pp,-1,NULL,0);
  if(need<=0) need=1;
  wchar_t *w=(wchar_t*)calloc(need+2,sizeof(wchar_t));
  MultiByteToWideChar(cp,0,pp,-1,w,need);
  char *u=WideToUtf8Alloc(w,-1);
  free(w);
  free(raw);
  return u;
}
int valid=1;
for(char *q=pp;
*q;
){
  unsigned char c=(unsigned char)*q;
  int need=0;
  if(c<0x80) need=1;
  else if((c&0xE0)==0xC0) need=2;
  else if((c&0xF0)==0xE0) need=3;
  else if((c&0xF8)==0xF0) need=4;
  else {
    valid=0;
    break;
  }
for(int k=1;
k<need;
k++){
  if((unsigned char)q[k]==0||((unsigned char)q[k]&0xC0)!=0x80){
    valid=0;
    break;
  }
}
if(!valid) break;
q+=need;
}
if(valid){
  if(pp!=raw) memmove(raw,pp,strlen(pp)+1);
  return raw;
}
int need=MultiByteToWideChar(1256,0,pp,-1,NULL,0);
if(need<=0) need=1;
wchar_t *out=(wchar_t*)calloc(need+2,sizeof(wchar_t));
MultiByteToWideChar(1256,0,pp,-1,out,need);
char *u=WideToUtf8Alloc(out,-1);
free(out);
free(raw);
return u;
}
static char* ReadFileUtf8(const char *pathA){
  return ReadFileEncoded(pathA,E.encoding);
}
static int WriteFileEncoded(const char *pathA,const char *txt,int enc){
  wchar_t wp[MAX_PATH];
  MultiByteToWideChar(CP_UTF8,0,pathA,-1,wp,MAX_PATH);
  FILE *f=_wfopen(wp,L"wb");
  if(!f) return 0;
  if(enc==3){
    unsigned char bom[2]={
      0xFF,0xFE
    }
  ;
  fwrite(bom,1,2,f);
  int need=MultiByteToWideChar(CP_UTF8,0,txt,-1,NULL,0);
  wchar_t *w=(wchar_t*)calloc(need+2,sizeof(wchar_t));
  MultiByteToWideChar(CP_UTF8,0,txt,-1,w,need);
  fwrite(w,sizeof(wchar_t),wcslen(w),f);
  free(w);
  fclose(f);
  return 1;
}
if(enc==1||enc==2){
  int cp=EncCP(enc);
  int need=MultiByteToWideChar(CP_UTF8,0,txt,-1,NULL,0);
  wchar_t *w=(wchar_t*)calloc(need+2,sizeof(wchar_t));
  MultiByteToWideChar(CP_UTF8,0,txt,-1,w,need);
  int na=WideCharToMultiByte(cp,0,w,-1,NULL,0,NULL,NULL);
  char *a=(char*)malloc(na+2);
  WideCharToMultiByte(cp,0,w,-1,a,na,NULL,NULL);
  fwrite(a,1,strlen(a),f);
  free(w);
  free(a);
  fclose(f);
  return 1;
}
fwrite(txt,1,strlen(txt),f);
fclose(f);
return 1;
}
static int WriteFileUtf8(const char *pathA,const char *txt){
  return WriteFileEncoded(pathA,txt,E.encoding);
}
static void ReloadWithEncoding(int enc){
  E.encoding=enc;
  Buf *t=CurBuf();
  if(!t->file[0]){
    UpdateStatus();
    return;
  }
if(t->dirty){
  if(MessageBoxA(E.hwnd,"Unsaved changes will be lost. Continue?","Reload",MB_YESNO)==IDNO) return;
}
char *u8=ReadFileEncoded(t->file,enc);
if(!u8){
  MessageBoxA(E.hwnd,"Could not read file.","Encoding",MB_OK);
  return;
}
PushUndo();
Buf_Split(t,u8);
free(u8);
t->dirty=0;
UpdateStatus();
InvalidateRect(E.hwnd,NULL,FALSE);
}
static int DoSaveTab(Buf *b){
  if(!b->file[0]) return 0;
  char *all=Buf_Join(b);
  int ok=WriteFileUtf8(b->file,all);
  free(all);
  if(ok){
    b->dirty=0;
    UpdateStatus();
  }
return ok;
}
static void DoSaveAs(void){
  OPENFILENAMEA ofn;
  memset(&ofn,0,sizeof(ofn));
  char file[MAX_PATH]="";
  ofn.lStructSize=sizeof(ofn);
  ofn.hwndOwner=E.hwnd;
  ofn.lpstrFile=file;
  ofn.nMaxFile=MAX_PATH;
  ofn.lpstrFilter="Text Files\0*.txt\0Code Files\0*.c;*.h;*.rs;*.py;*.js\0All Files\0*.*\0";
  ofn.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
  if(GetSaveFileNameA(&ofn)){
    Buf *t=CurBuf();
    strncpy(t->file,file,MAX_PATH-1);
    DoSaveTab(t);
  }
}
static void DoOpen(void){
  OPENFILENAMEA ofn;
  memset(&ofn,0,sizeof(ofn));
  char file[MAX_PATH]="";
  ofn.lStructSize=sizeof(ofn);
  ofn.hwndOwner=E.hwnd;
  ofn.lpstrFile=file;
  ofn.nMaxFile=MAX_PATH;
  ofn.lpstrFilter="Code Files\0*.c;*.h;*.rs;*.py;*.js;*.html;*.txt;*.md\0All Files\0*.*\0";
  ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_HIDEREADONLY;
  if(!GetOpenFileNameA(&ofn)) return;
  char *u8=ReadFileUtf8(file);
  if(!u8){
    MessageBoxA(E.hwnd,"Could not read this file.","Open",MB_OK);
    return;
  }
Buf *cur=CurBuf();
int empty=(cur->file[0]==0 && (!cur->lines[0]||cur->lines[0][0]==0) && cur->lineCount<=1);
if(!empty){
  if(E.tabCount>=ED_MAX_TABS){
    MessageBoxA(E.hwnd,"Too many tabs. Close one first.","Tabs",MB_OK);
    free(u8);
    return;
  }
E.curTab=E.tabCount;
E.tabCount++;
Buf_Init(&E.tabs[E.curTab].buf);
}
Buf *t=CurBuf();
Buf_Split(t,u8);
free(u8);
strncpy(t->file,file,MAX_PATH-1);
t->dirty=0;
UpdateStatus();
}
static void DoFind(void){
  if(!E.findText[0]) return;
  Buf *t=CurBuf();
  char *all=Buf_Join(t);
  E.findTotal=0;
  char *p=all;
  while((p=strstr(p,E.findText))!=NULL){
    E.findTotal++;
    p+=strlen(E.findText);
  }
if(E.findTotal==0){
  MessageBoxA(E.hwnd,"Not found","Find",MB_OK);
  free(all);
  E.findCur=0;
  UpdateStatus();
  return;
}
int offset=0;
for(int i=0;
i<t->caretLine;
i++) offset+=(int)strlen(t->lines[i])+1;
offset+=t->selActive?t->selC2:t->caretCol;
char *found=(offset<(int)strlen(all))?strstr(all+offset,E.findText):NULL;
int pos;
if(found) pos=(int)(found-all);
else {
  found=strstr(all,E.findText);
  pos=(int)(found-all);
}
int line=0,col=pos;
for(int i=0;
i<t->lineCount;
i++){
  int l=(int)strlen(t->lines[i])+1;
  if(col<l){
    line=i;
    break;
  }
col-=l;
}
t->caretLine=line;
t->caretCol=col;
t->selActive=1;
t->selL1=line;
t->selC1=col;
t->selL2=line;
t->selC2=col+(int)strlen(E.findText);
E.findCur=0;
p=all;
while(p<=found){
  if(strncmp(p,E.findText,strlen(E.findText))==0) E.findCur++;
  p++;
}
if(E.findCur==0) E.findCur=1;
if(t->caretLine<t->scrollY) t->scrollY=t->caretLine;
int vis=VisibleLines();
if(t->caretLine>=t->scrollY+vis) t->scrollY=t->caretLine-vis+1;
free(all);
UpdateStatus();
}
static void DoReplaceOne(void){
  if(!E.findText[0]) return;
  Buf *t=CurBuf();
  if(t->selActive && t->selL1==t->selL2){
    int len=t->selC2-t->selC1;
    if(len==(int)strlen(E.findText)){
      char *line=t->lines[t->selL1];
      if(line && strncmp(line+t->selC1,E.findText,len)==0){
        PushUndo();
        DeleteSel();
        InsertUtf8(E.replaceText,(int)strlen(E.replaceText));
        t->dirty=1;
        TouchEdit();
        UpdateStatus();
        DoFind();
        return;
      }
  }
}
DoFind();
}
static void DoReplaceAll(void){
  if(!E.findText[0]) return;
  Buf *t=CurBuf();
  char *all=Buf_Join(t);
  size_t fl=strlen(E.findText), rl=strlen(E.replaceText);
  int count=0;
  char *pp=all;
  while((pp=strstr(pp,E.findText))!=NULL){
    count++;
    pp+=fl;
  }
if(count==0){
  MessageBoxA(E.hwnd,"Not found","Replace",MB_OK);
  free(all);
  return;
}
PushUndo();
size_t newLen=strlen(all)+count*(rl>fl?rl-fl:0)+1024;
char *out=(char*)malloc(newLen);
char *w=out;
char *src=all;
char *f;
while((f=strstr(src,E.findText))!=NULL){
  size_t n=f-src;
  memcpy(w,src,n);
  w+=n;
  memcpy(w,E.replaceText,rl);
  w+=rl;
  src=f+fl;
}
strcpy(w,src);
Buf_Split(t,out);
free(out);
free(all);
t->dirty=1;
TouchEdit();
char msg[128];
snprintf(msg,sizeof(msg),"Replaced %d occurrence(s).",count);
MessageBoxA(E.hwnd,msg,"Replace All",MB_OK);
UpdateStatus();
}
static LRESULT CALLBACK FindDlgProc(HWND h,UINT m,WPARAM w,LPARAM l){
  switch(m){
    case WM_CREATE: {
      HINSTANCE hi=(HINSTANCE)GetWindowLongPtr(h,GWLP_HINSTANCE);
      CreateWindowExA(0,"STATIC","Find what:",WS_CHILD|WS_VISIBLE,10,12,70,20,h,NULL,hi,NULL);
      E.findEdit=CreateWindowExA(0,"EDIT","",WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOHSCROLL,85,10,200,22,h,NULL,hi,NULL);
      CreateWindowExA(0,"STATIC","Replace with:",WS_CHILD|WS_VISIBLE,10,40,80,20,h,NULL,hi,NULL);
      E.replaceEdit=CreateWindowExA(0,"EDIT","",WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOHSCROLL,95,38,190,22,h,NULL,hi,NULL);
      CreateWindowExA(0,"BUTTON","Find Next",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,295,10,110,22,h,(HMENU)(UINT_PTR)ID_FIND_NEXT,hi,NULL);
      CreateWindowExA(0,"BUTTON","Replace One",WS_CHILD|WS_VISIBLE,295,38,110,22,h,(HMENU)(UINT_PTR)ID_FIND_REPLACE,hi,NULL);
      CreateWindowExA(0,"BUTTON","Replace All",WS_CHILD|WS_VISIBLE,295,66,110,22,h,(HMENU)(UINT_PTR)ID_FIND_REPLACE_ALL,hi,NULL);
      CreateWindowExA(0,"BUTTON","Close",WS_CHILD|WS_VISIBLE,295,94,110,22,h,(HMENU)(UINT_PTR)ID_FIND_CLOSE,hi,NULL);
      SetFocus(E.findEdit);
      break;
    }
  case WM_COMMAND: {
    int id=LOWORD(w);
    char buf[256];
    char rbuf[256];
    GetWindowTextA(E.findEdit,buf,256);
    strncpy(E.findText,buf,255);
    if(E.replaceEdit){
      GetWindowTextA(E.replaceEdit,rbuf,256);
      strncpy(E.replaceText,rbuf,255);
    }
  if(id==ID_FIND_NEXT){
    DoFind();
    SetFocus(E.findEdit);
    break;
  }
if(id==ID_FIND_REPLACE){
  DoReplaceOne();
  SetFocus(E.findEdit);
  break;
}
if(id==ID_FIND_REPLACE_ALL){
  DoReplaceAll();
  SetFocus(E.findEdit);
  break;
}
if(id==ID_FIND_CLOSE){
  DestroyWindow(h);
  break;
}
break;
}
case WM_CLOSE: DestroyWindow(h);
break;
case WM_DESTROY: E.findDlg=NULL;
E.findEdit=NULL;
E.replaceEdit=NULL;
SetFocus(E.hwnd);
break;
default: return DefWindowProc(h,m,w,l);
}
return 0;
}
static void OpenFindDialog(void){
  if(E.findDlg){
    ShowWindow(E.findDlg,SW_SHOW);
    if(E.findEdit) SetFocus(E.findEdit);
    return;
  }
HINSTANCE hi=(HINSTANCE)GetWindowLongPtr(E.hwnd,GWLP_HINSTANCE);
WNDCLASSA wc;
memset(&wc,0,sizeof(wc));
wc.lpfnWndProc=FindDlgProc;
wc.hInstance=hi;
wc.lpszClassName="MiniEditFindDlg";
wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
wc.hCursor=LoadCursor(NULL,IDC_ARROW);
RegisterClassA(&wc);
RECT r;
GetWindowRect(E.hwnd,&r);
E.findDlg=CreateWindowExA(0,"MiniEditFindDlg","Find & Replace - MiEit-Sample",WS_POPUP|WS_CAPTION|WS_SYSMENU,r.left+150,r.top+100,420,130,E.hwnd,NULL,hi,NULL);
if(E.findDlg){
  ShowWindow(E.findDlg,SW_SHOW);
  UpdateWindow(E.findDlg);
}
}
static HMENU MakeMenu(void){
  HMENU bar=CreateMenu();
  HMENU f=CreateMenu();
  AppendMenuA(f,MF_STRING,IDM_NEW,"&New Tab  Ctrl+N");
  AppendMenuA(f,MF_STRING,IDM_OPEN,"&Open...  Ctrl+O");
  AppendMenuA(f,MF_STRING,IDM_SAVE,"&Save  Ctrl+S");
  AppendMenuA(f,MF_STRING,IDM_SAVEAS,"Save &As...");
  AppendMenuA(f,MF_SEPARATOR,0,NULL);
  AppendMenuA(f,MF_STRING,IDM_CLOSETAB,"Close Tab");
  AppendMenuA(f,MF_SEPARATOR,0,NULL);
  AppendMenuA(f,MF_STRING,IDM_EXIT,"E&xit");
  HMENU v=CreateMenu();
  AppendMenuA(v,MF_STRING,IDM_DARK,"&Dark Mode");
  AppendMenuA(v,MF_SEPARATOR,0,NULL);
  AppendMenuA(v,MF_STRING,IDM_ZOOMIN,"Zoom &In  Ctrl++");
  AppendMenuA(v,MF_STRING,IDM_ZOOMOUT,"Zoom &Out  Ctrl+-");
  HMENU tl=CreateMenu();
  AppendMenuA(tl,MF_STRING,IDM_STATS,"File &Info");
  AppendMenuA(tl,MF_SEPARATOR,0,NULL);
  AppendMenuA(tl,MF_STRING,IDM_UNDO,"&Undo  Ctrl+Z");
  AppendMenuA(tl,MF_STRING,IDM_FIND,"&Find...  Ctrl+F");
  AppendMenuA(tl,MF_SEPARATOR,0,NULL);
  AppendMenuA(tl,MF_STRING,IDM_ENC_UTF8,"Encoding: &UTF-8");
  AppendMenuA(tl,MF_STRING,IDM_ENC_1256,"Encoding: &Arabic 1256");
  AppendMenuA(tl,MF_STRING,IDM_ENC_1252,"Encoding: &Western 1252");
  AppendMenuA(tl,MF_STRING,IDM_ENC_UTF16,"Encoding: UTF-&16 LE");
  AppendMenuA(tl,MF_STRING,IDM_HEX,"&Hex View  (look like hex)");
  AppendMenuA(bar,MF_POPUP,(UINT_PTR)f,"&File");
  AppendMenuA(bar,MF_POPUP,(UINT_PTR)v,"&View");
  AppendMenuA(bar,MF_POPUP,(UINT_PTR)tl,"&Tools");
  return bar;
}
static void SwitchTab(int idx){
  if(idx<0||idx>=E.tabCount) return;
  E.curTab=idx;
  UpdateStatus();
}
static void CloseTabSafe(int idx){
  if(E.tabCount<=1) return;
  Buf *t=&E.tabs[idx].buf;
  if(t->dirty){
    int r=MessageBoxA(E.hwnd,"This tab has unsaved changes. Save before closing?","Save Tab?",MB_YESNOCANCEL);
    if(r==IDCANCEL) return;
    if(r==IDYES){
      int old=E.curTab;
      E.curTab=idx;
      if(!t->file[0]) DoSaveAs();
      else DoSaveTab(t);
      E.curTab=old;
      if(t->dirty) return;
    }
}
Buf_FreeLines(t);
for(int i=idx;
i<E.tabCount-1;
i++) E.tabs[i]=E.tabs[i+1];
memset(&E.tabs[E.tabCount-1],0,sizeof(Tab));
Buf_Init(&E.tabs[E.tabCount-1].buf);
E.tabCount--;
if(E.curTab>=E.tabCount) E.curTab=E.tabCount-1;
UpdateStatus();
}
static LRESULT CALLBACK WndProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
  switch(msg){
    case WM_CREATE: {
      E.hwnd=hwnd;
      Editor_Init();
      E.hwnd=hwnd;
      ApplyFont();
      UpdateStatus();
      break;
    }
  case WM_SIZE: InvalidateRect(hwnd,NULL,FALSE);
  break;
  case WM_NCHITTEST: {
    POINT pt={
      LOWORD(lp),HIWORD(lp)
    }
  ;
  ScreenToClient(hwnd,&pt);
  RECT rc;
  GetClientRect(hwnd,&rc);
  int bx=6;
  if(pt.x<bx&&pt.y<bx) return HTTOPLEFT;
  if(pt.x>rc.right-bx&&pt.y<bx) return HTTOPRIGHT;
  if(pt.x<bx&&pt.y>rc.bottom-bx) return HTBOTTOMLEFT;
  if(pt.x>rc.right-bx&&pt.y>rc.bottom-bx) return HTBOTTOMRIGHT;
  if(pt.y<bx) return HTTOP;
  if(pt.y>rc.bottom-bx) return HTBOTTOM;
  if(pt.x<bx) return HTLEFT;
  if(pt.x>rc.right-bx) return HTRIGHT;
  if(pt.y>=0&&pt.y<ED_HEADER_H){
    if(pt.x>=rc.right-108) return HTCLIENT;
    return HTCAPTION;
  }
return HTCLIENT;
}
case WM_SETCURSOR: {
  POINT pt;
  GetCursorPos(&pt);
  ScreenToClient(hwnd,&pt);
  int ba=ButtonAt(pt.x,pt.y);
  RECT rc2;
  GetClientRect(hwnd,&rc2);
  if(ba!=-1){
    SetCursor(LoadCursor(NULL,IDC_HAND));
    return TRUE;
  }
if(pt.x>=rc2.right-ED_SCROLL_W && pt.y>=ContentTop() && pt.y<ContentBottom()){
  SetCursor(LoadCursor(NULL,IDC_HAND));
  return TRUE;
}
if(pt.y>=ContentTop() && pt.y<ContentBottom() && pt.x>=ED_GUTTER_W && pt.x<rc2.right-ED_SCROLL_W){
  SetCursor(LoadCursor(NULL,IDC_IBEAM));
  return TRUE;
}
SetCursor(LoadCursor(NULL,IDC_ARROW));
return TRUE;
}
case WM_ERASEBKGND: return 1;
case WM_PAINT: DoPaint(hwnd);
break;
case WM_MOUSEMOVE: {
  int x=LOWORD(lp),y=HIWORD(lp);
  E.hoverBtn=-1;
  E.hoverTab=-1;
  E.hoverHdr=-1;
  E.hoverLine=-1;
  E.hoverClose=-1;
  int ba=ButtonAt(x,y);
  if(ba>=300&&ba<=302) E.hoverHdr=ba;
  else if(ba>=100&&ba<100+E.tabCount) E.hoverTab=ba-100;
  for(int ci=0;ci<E.tabCount;ci++) if(TabCloseHit(ci,x,y)) E.hoverClose=ci;
  else if(ba>=0&&ba<4) E.hoverBtn=ba;
  else if(y>=ContentTop()&&y<ContentBottom()){
    int li2,co2;
    CaretFromXY(x,y,&li2,&co2);
    E.hoverLine=li2;
  }
if(E.hScrollDrag){
  RECT rc;
  GetClientRect(hwnd,&rc);
  int trackX=ED_GUTTER_W, trackW=rc.right-ED_SCROLL_W-ED_GUTTER_W-8;
  int thumbW=trackW/3;
  if(thumbW<30) thumbW=30;
  int mx=MaxScrollX();
  int dx=x-E.hScrollDragX;
  int ns=E.hScrollDragScroll+(trackW-thumbW>0?dx*mx/(trackW-thumbW):0);
  if(ns<0) ns=0;
  if(ns>mx) ns=mx;
  CurBuf()->scrollX=ns;
  UpdateStatus();
  break;
}
if(E.scrollDrag){
  RECT rc;
  GetClientRect(hwnd,&rc);
  int sbH=ContentBottom()-ContentTop();
  int total=CurBuf()->lineCount;
  int vis=VisibleLines();
  int maxS=total-vis;
  if(maxS<0) maxS=0;
  int dy=y-E.scrollDragY;
  int ns=E.scrollDragScroll+(sbH>0?dy*maxS/sbH:0);
  if(ns<0) ns=0;
  if(ns>maxS) ns=maxS;
  CurBuf()->scrollY=ns;
  UpdateStatus();
  break;
}
if(E.dragging){
  int li2,co2;
  CaretFromXY(x,y,&li2,&co2);
  Buf *tt2=CurBuf();
  tt2->selActive=1;
  tt2->selL1=E.dragL;
  tt2->selC1=E.dragC;
  tt2->selL2=li2;
  tt2->selC2=co2;
  tt2->caretLine=li2;
  tt2->caretCol=co2;
  UpdateStatus();
}
InvalidateRect(hwnd,NULL,FALSE);
break;
}
case WM_LBUTTONDOWN: {
  int x=LOWORD(lp),y=HIWORD(lp);
  Buf *t=CurBuf();
  int ba=ButtonAt(x,y);
  if(ba>=300&&ba<=302){
    if(ba==300) ShowWindow(hwnd,SW_MINIMIZE);
    if(ba==301) ShowWindow(hwnd,IsZoomed(hwnd)?SW_RESTORE:SW_MAXIMIZE);
    if(ba==302) SendMessage(hwnd,WM_CLOSE,0,0);
    break;
  }
if(ba>=100&&ba<100+E.tabCount){
  int closed=0;
  for(int ci=0;ci<E.tabCount;ci++){
    if(TabCloseHit(ci,x,y)){
      CloseTabSafe(ci);
      closed=1;
      break;
    }
  }
  if(!closed) SwitchTab(ba-100);
  break;
}
if(ba==200){
  if(E.tabCount<ED_MAX_TABS){
    E.curTab=E.tabCount;
    E.tabCount++;
    Buf_Init(&E.tabs[E.curTab].buf);
    UpdateStatus();
  }
break;
}
if(ba>=0&&ba<4){
  if(ba==0){
    if(E.tabCount<ED_MAX_TABS){
      E.curTab=E.tabCount;
      E.tabCount++;
      Buf_Init(&E.tabs[E.curTab].buf);
      UpdateStatus();
    }
}
if(ba==1) DoOpen();
if(ba==2){
  if(!t->file[0]) DoSaveAs();
  else DoSaveTab(t);
}
if(ba==3) ShowToolsMenu(x,y);
break;
}
if(ba==400){
  E.hScrollDrag=1;
  E.hScrollDragX=x;
  E.hScrollDragScroll=CurBuf()->scrollX;
  SetCapture(hwnd);
  break;
}
if(x>=0 && y>=ContentTop() && y<ContentBottom() && x>=0){
  RECT rc;
  GetClientRect(hwnd,&rc);
  if(x>=rc.right-ED_SCROLL_W){
    E.scrollDrag=1;
    E.scrollDragY=y;
    E.scrollDragScroll=CurBuf()->scrollY;
    SetCapture(hwnd);
    break;
  }
}
if(y>=ContentTop() && y<ContentBottom()){
  int li2,co2;
  CaretFromXY(x,y,&li2,&co2);
  t->caretLine=li2;
  t->caretCol=co2;
  t->selActive=0;
  E.dragging=1;
  E.dragL=li2;
  E.dragC=co2;
  SetCapture(hwnd);
  SetFocus(hwnd);
  UpdateStatus();
}
break;
}
case WM_LBUTTONUP: E.dragging=0;
E.scrollDrag=0;
E.hScrollDrag=0;
ReleaseCapture();
break;
case WM_RBUTTONDOWN: {
  int x=LOWORD(lp),y=HIWORD(lp);
  if(y>=ContentTop() && y<ContentBottom()) ShowContextMenu(x,y);
  break;
}
case WM_MOUSEWHEEL: {
  int d=(short)HIWORD(wp);
  Buf *t=CurBuf();
  t->scrollY+= (d>0?-3:3);
  ClampScroll();
  UpdateStatus();
  break;
}
case WM_KEYDOWN: {
  Buf *t=CurBuf();
  if(GetKeyState(VK_CONTROL)&0x8000){
    if(wp=='O'){
      DoOpen();
      return 0;
    }
  if(wp=='S'){
    if(!t->file[0]) DoSaveAs();
    else DoSaveTab(t);
    InvalidateRect(hwnd,NULL,FALSE);
    return 0;
  }
if(wp=='N'){
  if(E.tabCount<ED_MAX_TABS){
    E.curTab=E.tabCount;
    E.tabCount++;
    Buf_Init(&E.tabs[E.curTab].buf);
    UpdateStatus();
  }
return 0;
}
if(wp=='F'){
  OpenFindDialog();
  return 0;
}
if(wp=='Z'){
  DoUndo();
  return 0;
}
if(wp=='A'){
  SelectAll();
  return 0;
}
if(wp=='C'){
  CopySel();
  return 0;
}
if(wp=='V'){
  PasteClip();
  EnsureCaretVisible();
  UpdateStatus();
  return 0;
}
if(wp=='X'){
  CutSel();
  return 0;
}
if(wp==VK_ADD||wp==187){
  E.fontSize+=2;
  ApplyFont();
  UpdateStatus();
  return 0;
}
if(wp==VK_SUBTRACT||wp==189){
  E.fontSize-=2;
  ApplyFont();
  UpdateStatus();
  return 0;
}
return 0;
}
if(E.hexMode){
  char *aa2=Buf_Join(CurBuf());
  int tt2=(int)strlen(aa2);
  free(aa2);
  if(tt2<1) tt2=1;
  switch(wp){
    case VK_LEFT: if(E.hexNibble==1) E.hexNibble=0;
    else {
      if(E.hexOff>0) E.hexOff--;
      E.hexNibble=1;
    }
  break;
  case VK_RIGHT: if(E.hexNibble==0) E.hexNibble=1;
  else {
    if(E.hexOff<tt2-1) E.hexOff++;
    E.hexNibble=0;
  }
break;
case VK_UP: E.hexOff-=16;
if(E.hexOff<0) E.hexOff=0;
break;
case VK_DOWN: E.hexOff+=16;
if(E.hexOff>tt2-1) E.hexOff=tt2-1;
break;
case VK_HOME: E.hexOff=(E.hexOff/16)*16;
E.hexNibble=0;
break;
case VK_END: E.hexOff=(E.hexOff/16)*16+15;
if(E.hexOff>tt2-1) E.hexOff=tt2-1;
break;
case VK_PRIOR: E.hexOff-=16*VisibleLines();
if(E.hexOff<0) E.hexOff=0;
break;
case VK_NEXT: E.hexOff+=16*VisibleLines();
if(E.hexOff>tt2-1) E.hexOff=tt2-1;
break;
case VK_ESCAPE: t->selActive=0;
break;
default: break;
}
HexEnsureVisible();
UpdateStatus();
break;
}
switch(wp){
  case VK_LEFT: MoveCaret(0,-1);
  break;
  case VK_RIGHT: MoveCaret(0,1);
  break;
  case VK_UP: MoveCaret(-1,0);
  break;
  case VK_DOWN: MoveCaret(1,0);
  break;
  case VK_HOME: t->caretCol=0;
  UpdateStatus();
  break;
  case VK_END: t->caretCol=(int)strlen(t->lines[t->caretLine]);
  UpdateStatus();
  break;
  case VK_DELETE: PushUndoTyping();
  DeleteChar();
  UpdateStatus();
  break;
  case VK_RETURN: PushUndo();
  NewLine();
  EnsureCaretVisible();
  UpdateStatus();
  break;
  case VK_BACK: PushUndoTyping();
  Backspace();
  EnsureCaretVisible();
  UpdateStatus();
  break;
  case VK_TAB: PushUndoTyping();
  InsertCharAscii(' ');
  InsertCharAscii(' ');
  InsertCharAscii(' ');
  InsertCharAscii(' ');
  UpdateStatus();
  break;
  case VK_ESCAPE: t->selActive=0;
  UpdateStatus();
  break;
}
break;
}
case WM_CHAR: {
  if(E.hexMode){
    int v=HexVal((int)wp);
    if(v>=0){
      HexEditNibble(v);
    }
  break;
}
if(wp==VK_BACK||wp==VK_RETURN||wp==VK_TAB||wp<32) break;
if(GetKeyState(VK_CONTROL)&0x8000) break;
PushUndoTyping();
if(wp<128){
  InsertCharAscii((char)wp);
}
else {
  wchar_t wc[2]={
    (wchar_t)wp,0
  }
;
char u8[8];
int n=WideCharToMultiByte(CP_UTF8,0,wc,1,u8,8,NULL,NULL);
if(n>0) InsertUtf8(u8,n);
}
EnsureCaretVisible();
UpdateStatus();
break;
}
case WM_COMMAND: {
  int id=LOWORD(wp);
  Buf *t=CurBuf();
  if(id==IDM_CTX_COPY){
    CopySel();
    break;
  }
if(id==IDM_CTX_CUT){
  CutSel();
  break;
}
if(id==IDM_CTX_PASTE){
  PasteClip();
  EnsureCaretVisible();
  UpdateStatus();
  break;
}
if(id==IDM_CTX_SELECTALL){
  SelectAll();
  break;
}
if(id==IDM_WRAP){
  E.wrap=!E.wrap;
  if(E.wrap) CurBuf()->scrollX=0;
  ClampScrollX();
  UpdateStatus();
  InvalidateRect(hwnd,NULL,TRUE);
  break;
}
if(id==IDM_FIND){
  OpenFindDialog();
  break;
}
if(id==IDM_ENC_UTF8){
  ReloadWithEncoding(0);
  break;
}
if(id==IDM_ENC_1256){
  ReloadWithEncoding(1);
  break;
}
if(id==IDM_ENC_1252){
  ReloadWithEncoding(2);
  break;
}
if(id==IDM_ENC_UTF16){
  ReloadWithEncoding(3);
  break;
}
if(id==IDM_NEW){
  if(E.tabCount<ED_MAX_TABS){
    E.curTab=E.tabCount;
    E.tabCount++;
    Buf_Init(&E.tabs[E.curTab].buf);
    UpdateStatus();
  }
break;
}
if(id==IDM_OPEN){
  DoOpen();
  break;
}
if(id==IDM_SAVE){
  if(!t->file[0]) DoSaveAs();
  else DoSaveTab(t);
  break;
}
if(id==IDM_SAVEAS){
  DoSaveAs();
  break;
}
if(id==IDM_EXIT){
  SendMessage(hwnd,WM_CLOSE,0,0);
  break;
}
if(id==IDM_DARK){
  E.dark=!E.dark;
  UpdateStatus();
  break;
}
if(id==IDM_ZOOMIN){
  E.fontSize+=2;
  ApplyFont();
  UpdateStatus();
  break;
}
if(id==IDM_ZOOMOUT){
  E.fontSize-=2;
  ApplyFont();
  UpdateStatus();
  break;
}
if(id==IDM_STATS){
  char msg[512];
  snprintf(msg,sizeof(msg),"Lines: %d\nEncoding: %s\nHex: %s\nWrap: %s",t->lineCount,EncName(E.encoding),E.hexMode?"ON":"OFF",E.wrap?"ON":"OFF");
  MessageBoxA(hwnd,msg,"File Info",MB_OK);
  break;
}
if(id==IDM_UNDO){
  DoUndo();
  break;
}
if(id==IDM_CLOSETAB){
  CloseTabSafe(E.curTab);
  break;
}
if(id==IDM_HEX){
  E.hexMode=!E.hexMode;
  E.hexOff=0;
  E.hexNibble=0;
  UpdateStatus();
  break;
}
break;
}
case WM_CLOSE: {
  Buf *t=CurBuf();
  if(t->dirty){
    int r=MessageBoxA(hwnd,"Unsaved changes. Save before exit?","Exit",MB_YESNOCANCEL);
    if(r==IDCANCEL) break;
    if(r==IDYES){
      if(!t->file[0]) DoSaveAs();
      else DoSaveTab(t);
      if(t->dirty) break;
    }
}
DestroyWindow(hwnd);
break;
}
case WM_DESTROY: PostQuitMessage(0);
break;
default: return DefWindowProc(hwnd,msg,wp,lp);
}
return 0;
}
int WINAPI WinMain(HINSTANCE hInst,HINSTANCE hPrev,LPSTR cmd,int show){
  (void)hPrev;
  (void)cmd;
  SetProcessDPIAware();
  WNDCLASSA wc;
  memset(&wc,0,sizeof(wc));
  wc.lpfnWndProc=WndProc;
  wc.hInstance=hInst;
  wc.lpszClassName="MiniEditV2";
  wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
  wc.hCursor=LoadCursor(NULL,IDC_IBEAM);
  RegisterClassA(&wc);
  HWND hwnd=CreateWindowExA(0,"MiniEditV2","MiEit-Sample - HI I khalid lol",WS_POPUP|WS_THICKFRAME|WS_SYSMENU|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1000,650,NULL,NULL,hInst,NULL);
  ShowWindow(hwnd,show);
  UpdateWindow(hwnd);
  MSG msg;
  while(GetMessage(&msg,NULL,0,0)){
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }
return (int)msg.wParam;
}
