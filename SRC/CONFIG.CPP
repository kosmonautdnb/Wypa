/*
  MIT License

  Copyright (c) 2026 Stefan Mader

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in all
  copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
  SOFTWARE.
*/
#define _CRT_SECURE_NO_WARNINGS
#include "CONFIG.HPP"
#include "IMGUI/IMGUI.H"
#ifdef OTHERPLATFORM
#define WATCOMGLAPI
#endif //OTHERPLATFORM
#include "STL/GL.H"
#include "STL/STRING.HPP"
#include "LAYERS.HPP"
#include "COLORFLD.HPP"
#include "TOOLS.HPP"

void initConfig() {
  sprintf(defaultCanvasAuthor,"<unknown>");
  defaultCanvasComment = "";

  palette.push_back(getImVec4Color(0xff000000));
  palette.push_back(getImVec4Color(0xffaa0000));
  palette.push_back(getImVec4Color(0xff00aa00));
  palette.push_back(getImVec4Color(0xffaaaa00));
  palette.push_back(getImVec4Color(0xff0000aa));
  palette.push_back(getImVec4Color(0xffaa00aa));
  palette.push_back(getImVec4Color(0xff0055aa));
  palette.push_back(getImVec4Color(0xffaaaaaa));
  palette.push_back(getImVec4Color(0xff555555));
  palette.push_back(getImVec4Color(0xffff5555));
  palette.push_back(getImVec4Color(0xff55ff55));
  palette.push_back(getImVec4Color(0xffffff55));
  palette.push_back(getImVec4Color(0xff5555ff));
  palette.push_back(getImVec4Color(0xffff55ff));
  palette.push_back(getImVec4Color(0xff55ffff));
  palette.push_back(getImVec4Color(0xffffffff));

  Brush *b;
  b = new Brush(); b->size = 1; brushes.push_back(b);
  b = new Brush(); b->size = 4; brushes.push_back(b);
  b = new Brush(); b->size = 8; brushes.push_back(b);
  b = new Brush(); b->size = 8; b->pressure = 0.3f; brushes.push_back(b);
  b = new Brush(); b->size = 16; brushes.push_back(b);
  b = new Brush(); b->size = 16; b->pressure = 0.3f; brushes.push_back(b);
  b = new Brush(); b->size = 32; brushes.push_back(b);
  b = new Brush(); b->size = 32; b->pressure = 0.3f; brushes.push_back(b);
  b = new Brush(); b->size = 64; brushes.push_back(b);
  b = new Brush(); b->size = 64; b->pressure = 0.3f; brushes.push_back(b);
  b = new Brush(); b->size = 128; brushes.push_back(b);
  b = new Brush(); b->size = 128; b->pressure = 0.3f; brushes.push_back(b);
  b = new Brush(); b->size = 8; b->aspect = 0.5f; b->rotation = 45.f; brushes.push_back(b);
  b = new Brush(); b->size = 16; b->aspect = 0.5f; b->rotation = 45.f; brushes.push_back(b);
  b = new Brush(); b->size = 32; b->aspect = 0.5f; b->rotation = 45.f; brushes.push_back(b);
  b = new Brush(); b->size = 64; b->aspect = 0.5f; b->rotation = 45.f; brushes.push_back(b);
  b = new Brush(); b->size = 128; b->aspect = 0.5f; b->rotation = 45.f; brushes.push_back(b);
  b = new Brush(); b->size = 8; b->edginess = 1.0f; b->pressure = 1.5f; brushes.push_back(b);
  b = new Brush(); b->size = 16; b->edginess = 1.0f; b->pressure = 1.5f; brushes.push_back(b);
  b = new Brush(); b->size = 32; b->edginess = 1.0f; b->pressure = 1.5f; brushes.push_back(b);
  b = new Brush(); b->size = 64; b->edginess = 1.0f; b->pressure = 1.5f; brushes.push_back(b);
  b = new Brush(); b->size = 128; b->edginess = 1.0f; b->pressure = 1.5f; brushes.push_back(b);
}

void freeConfig() {
}

double fps = 30.0;
double timeDelta = 0;
double mouseDX = 0, mouseDY = 0;
double programStartTimeSeconds = 0;
unsigned int mouseB = 0;
bool shift = false, ctrl = false, alt = false;
unsigned int controlKeyId = 0;
const char *appName = "WYPA";
uint32_t main_window_xres = 1024;
uint32_t main_window_yres = 768;
double aspectRatio = 16.0/9.0;
//double aspectRatio = 4.0/3.0;
const char *logFileName = "WYPA.LOG";
String appFolder;
bool refreshMasked = true;
int version = 104; const char *versionDesc = "Early alpha version for testing";
bool captureMouse = true;
double zoomStep = 1.25;
double scrollKeyPixels = main_window_xres/20;
unsigned int undoStageCount = 10;

bool debugWindowOn = false;
bool showToolTips = true;

extern int undoStackBytes;

#ifdef __WATCOMC__
#include <i86.h>
struct meminfo {
    unsigned LargestBlockAvail;
    unsigned MaxUnlockedPage;
    unsigned LargestLockablePage;
    unsigned LinAddrSpace;
    unsigned NumFreePagesAvail;
    unsigned NumPhysicalPagesFree;
    unsigned TotalPhysicalPages;
    unsigned FreeLinAddrSpace;
    unsigned SizeOfPageFile;
    unsigned Reserved[3];
} MemInfo;
#endif
#ifdef __DJGPP__
#include <dpmi.h>
//typedef struct {
//  unsigned long largest_available_free_block_in_bytes;
//  unsigned long maximum_unlocked_page_allocation_in_pages;
//  unsigned long maximum_locked_page_allocation_in_pages;
//  unsigned long linear_address_space_size_in_pages;
//  unsigned long total_number_of_unlocked_pages;
//  unsigned long total_number_of_free_pages;
//  unsigned long total_number_of_physical_pages;
//  unsigned long free_linear_address_space_in_pages;
//  unsigned long size_of_paging_file_partition_in_pages;
//  unsigned long reserved[3];
//} __dpmi_free_mem_info;
#endif

int getAdditionalMemoryFreeBytes() {
#ifdef __WATCOMC__
  union REGS regs;
  struct SREGS sregs;
  memset( &regs, 0, sizeof(regs) );
  memset( &sregs, 0, sizeof(sregs) );
  regs.w.ax = 0x500;
  sregs.es = FP_SEG( &MemInfo );
  regs.x.edi = FP_OFF( &MemInfo );
  int386x( 0x31, &regs, &regs, &sregs );
  int pageSize = 4096;
  int mem = 0;
  if (mem == 0 && MemInfo.LargestBlockAvail != 0xffffffff) mem = MemInfo.LargestBlockAvail;
  return mem;
#endif // __WATCOMC__
#ifdef __DJGPP__        
  __dpmi_free_mem_info memInfo;
  __dpmi_get_free_memory_information(&memInfo);
  int mem = 0;
  if (memInfo.largest_available_free_block_in_bytes  != 0xffffffff) mem = memInfo.largest_available_free_block_in_bytes;
  return mem;
#endif // __DJGPP__
#ifdef NOT_DOS
  return 256*1024*1024;
#endif // NOT_DOS
}

float getFreeMemoryInKb() {
  return (float)getAdditionalMemoryFreeBytes()/1024.f;
}

int getLayersByteCount() {
  int ret = 0;
  for (int i = 0; i < (int)canvas.size(); i++) {
    for (int j = 0; j < (int)canvas[i]->layers.size(); j++) {
      ret += canvas[i]->layers[j]->byteCount();
    }
    ret += canvas[i]->byteCount();
  }
  return ret;
}

extern Array<float> paintValues;
extern Array<unsigned int> paintBackground;
extern Array<unsigned short> quantization;
extern "C" {extern GLint glFrameBufferMultiSample;}

int getWatcomGLBytes() {
  int ret = 0;
  int multiSample = glFrameBufferMultiSample;
  if (glFrameBuffer != NULL) {
    ret += glFrameBufferWidth * glFrameBufferHeight * sizeof(unsigned int) * multiSample;
    if (refreshMasked) ret += glFrameBufferWidth * glFrameBufferHeight * sizeof(unsigned int) * multiSample;
  }
  if (glDepthBuffer != NULL) ret += glFrameBufferWidth * glFrameBufferHeight * sizeof(float) * multiSample;
  if (glStencilBuffer != NULL) ret += glFrameBufferWidth * glFrameBufferHeight * sizeof(unsigned char) * multiSample;
  return ret;
}

int getUsedTextureCount() {
  int count = 0; for (int i = 0; i < GLMAXTEXTURES; i++) if (glGetTexturePointer(i) != NULL) count++;
  return count;
}

int getUsedTextureBytes() {
  int bytes = 0; for (int i = 0; i < GLMAXTEXTURES; i++) if (glGetTexturePointer(i) != NULL) bytes += glGetTextureWidth(i)*glGetTextureHeight(i)*4;
  return bytes;
}

void showDebugWindow() {
  if (!debugWindowOn) return;
  int additionalSize = 0;
  additionalSize += (int)(paintValues.allocatedSize * sizeof(float));
  additionalSize += (int)(paintBackground.allocatedSize * sizeof(unsigned int));
  additionalSize += (int)(quantization.allocatedSize * sizeof(unsigned short));

  ImGui::PushStyleColor(ImGuiCol_TitleBg,ImVec4(0,0.75,0.75,0.5));
  ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(1,1,1,1));
  ImGui::Begin("Status window", &debugWindowOn, ImVec2(0,0),0.25,ImGuiWindowFlags_NoCollapse);
  ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0,0,0,1));
  ImGui::Text("Undo stack %.02fkb", undoStackBytes/1024.f);
  ImGui::Text("Layers %.02fkb", getLayersByteCount()/1024.f);
  ImGui::Text("Framebuffer(%dx%d) %.02fkb",glFrameBufferWidth,glFrameBufferHeight,getWatcomGLBytes()/1024.f);
  ImGui::Text("Additional memory %.02fkb",additionalSize/1024.f);
  ImGui::Text("Maybe free memory %.04fmb (maybe not reliable)", getAdditionalMemoryFreeBytes()/1024.f/1024.f);
  ImGui::Text("FPS %.02f (please compile with the newest DJGPP if that's a problem)",fps);
  ImGui::Text("Used WatcomGL textures: %d of %d\n", getUsedTextureCount(), GLMAXTEXTURES);
  ImGui::Text("WatcomGL texture memory: %.02fmb\n", (float)getUsedTextureBytes()/1024.f/1024.f);
  ImGui::PopStyleColor();
  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleColor();
}

String combined(const String &c) {
  return c;
}

char tempBuffer[256];

void toolTip(const char *fmt, ...) {
  if (!showToolTips) return;
  if (ImGui::IsItemHovered()) {
    ImGui::BeginTooltip();
    ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0.0,0.0,0.0,1));
    va_list args;
    va_start(args, fmt);
    ImGui::TextV(fmt, args);
    va_end(args);
    ImGui::PopStyleColor();
    ImGui::EndTooltip();
  }
}

void toolTip2(const char *fmt, ...) {
  if (!showToolTips) return;
  ImGui::BeginTooltip();
  ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0.0,0.0,0.0,1));
  va_list args;
  va_start(args, fmt);
  ImGui::TextV(fmt, args);
  va_end(args);
  ImGui::PopStyleColor();
  ImGui::EndTooltip();
}

float luminanceValues[3] = {0.2126f,0.7152f,0.0722f}; //{0.25,0.6,.15};
char defaultCanvasAuthor[PICTURENAMEMAX];
String defaultCanvasComment;
bool defaultCanvasGridOn = false;
int defaultCanvasGridStepX = 8;
int defaultCanvasGridStepY = 8;
int defaultCanvasGridOffsetX = 0;
int defaultCanvasGridOffsetY = 0;
double defaultCanvasZoom = 100.0;
double defaultCanvasPixelSizeX = 1.0;
double defaultCanvasPixelSizeY = 1.0;
double defaultCanvasRotation = 0;
bool useUndo = true;

// if you want to port Wypa to another platform than DOS, you could start here
// you need the #define __GLDISABLEDOSFUNCTIONS__ 1 at compiletime like gcc -D__GLDISABLEDOSFUNCTIONS__
// and maybe you need to update STL/DOS.HPP for dos functions.
// maybe you need to update case sensitivity for includes, maybe #include "STL/DOS.HPP" has to get #include "stl/dos.hpp"
//--
#ifdef OTHERPLATFORM
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define WIN32_EXTRA_LEAN
#include <windows.h>
#include <mmsystem.h>
static BITMAPINFO bmi = { {sizeof(BITMAPINFOHEADER),(LONG)main_window_xres,-(LONG)main_window_yres,1,32,BI_RGB,0,0,0,0,0},{0,0,0,0} };
static DEVMODE screenSettings = { {0},
    #if _MSC_VER < 1400
    0,0,148,0,0x001c0000,{0},0,0,0,0,0,0,0,0,0,{0},0,32,XRES,YRES,0,0,      // Visual C++ 6.0
    #else
    0,0,156,0,0x001c0000,{0},0,0,0,0,0,{0},0,32,main_window_xres,main_window_yres,{0}, 0,           // Visuatl Studio 2005
    #endif
    #if(WINVER >= 0x0400)
    0,0,0,0,0,0,
    #if (WINVER >= 0x0500) || (_WIN32_WINNT >= 0x0400)
    0,0
    #endif
    #endif
};
#include <time.h>
#include <conio.h>
unsigned int* frameBufferX = NULL;
float* depthBufferX = NULL;
GLdouble glStartClockX;
GLdouble glSecondsX() { return (GLdouble)(clock() - glStartClockX) / CLOCKS_PER_SEC; }
GLvoid glSetTimeX(GLdouble seconds) { glStartClockX = clock() - seconds * CLOCKS_PER_SEC; }
#define KEYBOARDBUFFERSIZE 100
unsigned int keyboardBuffer[KEYBOARDBUFFERSIZE] = { { 0 } };
unsigned int keyboardBufferWrite = 0;
unsigned int keyboardBufferRead = 0;
GLushort glNextKeyX() {
    if (keyboardBufferWrite != keyboardBufferRead) {
        unsigned int key = keyboardBuffer[keyboardBufferRead % KEYBOARDBUFFERSIZE];
        keyboardBufferRead = (keyboardBufferRead + 1) % KEYBOARDBUFFERSIZE;
        return (unsigned short)key;
    }
    return 0;
}
double mouseDeltaX_X = 0; double mouseDeltaY_X = 0;
GLvoid glNextMouseDeltaX(GLdouble* deltaX, GLdouble* deltaY) { 
    if (!captureMouse) { *deltaX = 0; *deltaY = 0; return ; }
    *deltaX = mouseDeltaX_X; *deltaY = mouseDeltaY_X;
    mouseDeltaX_X = mouseDeltaY_X = 0;
}
GLushort glMouseButtonsX() {
    if (!captureMouse) return 0;
    GLushort ret = GetAsyncKeyState(VK_LBUTTON) & 0x8000 ? GL_MOUSE_BUTTON_LEFT : 0;
    ret |= GetAsyncKeyState(VK_MBUTTON) & 0x8000 ? GL_MOUSE_BUTTON_MIDDLE : 0;
    ret |= GetAsyncKeyState(VK_RBUTTON) & 0x8000 ? GL_MOUSE_BUTTON_RIGHT : 0;
    return ret;
}
GLvoid glSpecialKeysX(GLboolean* shiftKey, GLboolean* ctrlKey, GLboolean* altKey) {
if (shiftKey != NULL) { *shiftKey = (GetAsyncKeyState(VK_LSHIFT) | GetAsyncKeyState(VK_RSHIFT)) & 0x8000 ? GL_TRUE : GL_FALSE; }
if (ctrlKey != NULL) { *ctrlKey = (GetAsyncKeyState(VK_LCONTROL) | GetAsyncKeyState(VK_RCONTROL)) & 0x8000 ? GL_TRUE : GL_FALSE; }
if (altKey != NULL) { *altKey = (GetAsyncKeyState(VK_LMENU) | GetAsyncKeyState(VK_RMENU)) & 0x8000 ? GL_TRUE : GL_FALSE; }
}
bool hasFocusX = true;
HDC hDC;
HWND hWnd;
__inline unsigned int ___swapRB(unsigned int k) {
    if (hasFocusX) return ((k & 0x00ff0000) >> 16) | ((k & 0x000000ff) << 16) | (k & 0xff00ff00);
    return (((((k & 0x00ff0000) >> 16) | ((k & 0x000000ff) << 16) | (k & 0xff00ff00))>>2)&0x3f3f3f3f);
}
bool lastMX = captureMouse;
GLvoid glRefreshX() {
    unsigned int* blitti = new unsigned int[glFrameBufferWidth * glFrameBufferHeight];
    for (int i = 0; i < glFrameBufferWidth * glFrameBufferHeight; i++) blitti[i] = ___swapRB(glFrameBuffer[i]);
    StretchDIBits(hDC, 0, 0, glFrameBufferWidth, glFrameBufferHeight, 0, 0, glFrameBufferWidth, glFrameBufferHeight, blitti, &bmi, DIB_RGB_COLORS, SRCCOPY);
    delete[] blitti;
    MSG msg;
    while(PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
    {
        //done |= (GetAsyncKeyState(VK_ESCAPE) != 0);
        //if (msg.message == WM_QUIT) ..
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    Sleep(2);
    if (lastMX != captureMouse) { lastMX = captureMouse; ShowCursor(!lastMX); }
}
GLvoid glDoneX() {
    if (frameBufferX != NULL) { free(frameBufferX); frameBufferX = NULL; }
    if (depthBufferX != NULL) { free(depthBufferX); depthBufferX = NULL; }
}

#define MOD_CTRLX (0x80000000)
#define MOD_ALTX (0x40000000)
#define MOD_SHIFTX (0x20000000)
#define KEYMACX(WINDOWSKEY,DOSKEY) (WINDOWSKEY),(DOSKEY),
#define SPECIALKEYCOUNTX (sizeof(specialKeysX)/sizeof(unsigned int)/2)
#define KEYCTRLX(WINDOWSKEY) (WINDOWSKEY|MOD_CTRLX)
#define KEYALTX(WINDOWSKEY) (WINDOWSKEY|MOD_ALTX)
#define KEYSHIFTX(WINDOWSKEY) (WINDOWSKEY|MOD_SHIFTX)
unsigned int specialKeysX[] = {
    KEYMACX(VK_ESCAPE,GL_VK_ESCAPE)
    KEYMACX(VK_RETURN,GL_VK_ENTER)
    KEYMACX(VK_UP,GL_VK_UP)
    KEYMACX(VK_NAVIGATION_UP,GL_VK_PAGEUP)
    KEYMACX(VK_LEFT,GL_VK_LEFT)
    KEYMACX(VK_RIGHT,GL_VK_RIGHT)
    KEYMACX(KEYCTRLX(VK_LEFT),GL_VK_LEFT_CTRL)
    KEYMACX(KEYCTRLX(VK_RIGHT),GL_VK_RIGHT_CTRL)
    KEYMACX(VK_DOWN,GL_VK_DOWN)
    KEYMACX(VK_NAVIGATION_DOWN,GL_VK_PAGEDOWN)
    KEYMACX(VK_HOME,GL_VK_POS1)
    KEYMACX(VK_HOME,GL_VK_HOME)
    KEYMACX(VK_END,GL_VK_END)
    KEYMACX(VK_F1,GL_VK_F1)
    KEYMACX(VK_F2,GL_VK_F2)
    KEYMACX(VK_F3,GL_VK_F3)
    KEYMACX(VK_F4,GL_VK_F4)
    KEYMACX(VK_F5,GL_VK_F5)
    KEYMACX(VK_F6,GL_VK_F6)
    KEYMACX(VK_F7,GL_VK_F7)
    KEYMACX(VK_F8,GL_VK_F8)
    KEYMACX(VK_F9,GL_VK_F9)
    KEYMACX(VK_F10,GL_VK_F10)
    KEYMACX(KEYCTRLX(VK_F1),GL_VK_F1_CTRL)
    KEYMACX(KEYCTRLX(VK_F2),GL_VK_F2_CTRL)
    KEYMACX(KEYCTRLX(VK_F3),GL_VK_F3_CTRL)
    KEYMACX(KEYCTRLX(VK_F4),GL_VK_F4_CTRL)
    KEYMACX(KEYCTRLX(VK_F5),GL_VK_F5_CTRL)
    KEYMACX(KEYCTRLX(VK_F6),GL_VK_F6_CTRL)
    KEYMACX(KEYCTRLX(VK_F7),GL_VK_F7_CTRL)
    KEYMACX(KEYCTRLX(VK_F8),GL_VK_F8_CTRL)
    KEYMACX(KEYCTRLX(VK_F9),GL_VK_F9_CTRL)
    KEYMACX(KEYCTRLX(VK_F10),GL_VK_F10_CTRL)
    KEYMACX(KEYSHIFTX(VK_F1),GL_VK_F1_SHIFT)
    KEYMACX(KEYSHIFTX(VK_F2),GL_VK_F2_SHIFT)
    KEYMACX(KEYSHIFTX(VK_F3),GL_VK_F3_SHIFT)
    KEYMACX(KEYSHIFTX(VK_F4),GL_VK_F4_SHIFT)
    KEYMACX(KEYSHIFTX(VK_F5),GL_VK_F5_SHIFT)
    KEYMACX(KEYSHIFTX(VK_F6),GL_VK_F6_SHIFT)
    KEYMACX(KEYSHIFTX(VK_F7),GL_VK_F7_SHIFT)
    KEYMACX(KEYSHIFTX(VK_F8),GL_VK_F8_SHIFT)
    KEYMACX(KEYSHIFTX(VK_F9),GL_VK_F9_SHIFT)
    KEYMACX(KEYSHIFTX(VK_F10),GL_VK_F10_SHIFT)
    KEYMACX(KEYALTX('q'),GL_VK_Q_ALT)
    KEYMACX(KEYALTX('w'),GL_VK_W_ALT)
    KEYMACX(KEYALTX('e'),GL_VK_E_ALT)
    KEYMACX(KEYALTX('r'),GL_VK_R_ALT)
    KEYMACX(KEYALTX('t'),GL_VK_T_ALT)
    KEYMACX(KEYALTX('z'),GL_VK_Z_ALT)
    KEYMACX(KEYALTX('u'),GL_VK_U_ALT)
    KEYMACX(KEYALTX('i'),GL_VK_I_ALT)
    KEYMACX(KEYALTX('o'),GL_VK_O_ALT)
    KEYMACX(KEYALTX('p'),GL_VK_P_ALT)
    KEYMACX(KEYALTX('a'),GL_VK_A_ALT)
    KEYMACX(KEYALTX('s'),GL_VK_S_ALT)
    KEYMACX(KEYALTX('d'),GL_VK_D_ALT)
    KEYMACX(KEYALTX('f'),GL_VK_F_ALT)
    KEYMACX(KEYALTX('g'),GL_VK_G_ALT)
    KEYMACX(KEYALTX('h'),GL_VK_H_ALT)
    KEYMACX(KEYALTX('j'),GL_VK_J_ALT)
    KEYMACX(KEYALTX('k'),GL_VK_K_ALT)
    KEYMACX(KEYALTX('l'),GL_VK_L_ALT)
    KEYMACX(KEYALTX('y'),GL_VK_Y_ALT)
    KEYMACX(KEYALTX('x'),GL_VK_X_ALT)
    KEYMACX(KEYALTX('c'),GL_VK_C_ALT)
    KEYMACX(KEYALTX('v'),GL_VK_V_ALT)
    KEYMACX(KEYALTX('b'),GL_VK_B_ALT)
    KEYMACX(KEYALTX('n'),GL_VK_N_ALT)
    KEYMACX(KEYALTX('m'),GL_VK_M_ALT)
    KEYMACX(VK_TAB,GL_VK_TAB)
    KEYMACX(KEYSHIFTX(VK_TAB),GL_VK_TAB_SHIFT)
    KEYMACX(VK_DELETE,GL_VK_ENTF)
    KEYMACX(VK_INSERT,GL_VK_INSERT)
    KEYMACX(VK_BACK,GL_VK_BACKSPACE)
    KEYMACX(KEYCTRLX('a'),GL_VK_A_CTRL)
    KEYMACX(KEYCTRLX('b'),GL_VK_B_CTRL)
    KEYMACX(KEYCTRLX('c'),GL_VK_C_CTRL)
    KEYMACX(KEYCTRLX('d'),GL_VK_D_CTRL)
    KEYMACX(KEYCTRLX('e'),GL_VK_E_CTRL)
    KEYMACX(KEYCTRLX('f'),GL_VK_F_CTRL)
    KEYMACX(KEYCTRLX('g'),GL_VK_G_CTRL)
    KEYMACX(KEYCTRLX('h'),GL_VK_H_CTRL)
    KEYMACX(KEYCTRLX('i'),GL_VK_I_CTRL)
    KEYMACX(KEYCTRLX('j'),GL_VK_J_CTRL)
    KEYMACX(KEYCTRLX('k'),GL_VK_K_CTRL)
    KEYMACX(KEYCTRLX('l'),GL_VK_L_CTRL)
    KEYMACX(KEYCTRLX('m'),GL_VK_M_CTRL)
    KEYMACX(KEYCTRLX('n'),GL_VK_N_CTRL)
    KEYMACX(KEYCTRLX('o'),GL_VK_O_CTRL)
    KEYMACX(KEYCTRLX('p'),GL_VK_P_CTRL)
    KEYMACX(KEYCTRLX('q'),GL_VK_Q_CTRL)
    KEYMACX(KEYCTRLX('r'),GL_VK_R_CTRL)
    KEYMACX(KEYCTRLX('s'),GL_VK_S_CTRL)
    KEYMACX(KEYCTRLX('t'),GL_VK_T_CTRL)
    KEYMACX(KEYCTRLX('u'),GL_VK_U_CTRL)
    KEYMACX(KEYCTRLX('v'),GL_VK_V_CTRL)
    KEYMACX(KEYCTRLX('w'),GL_VK_W_CTRL)
    KEYMACX(KEYCTRLX('x'),GL_VK_X_CTRL)
    KEYMACX(KEYCTRLX('y'),GL_VK_Y_CTRL)
    KEYMACX(KEYCTRLX('z'),GL_VK_Z_CTRL)
    KEYMACX(KEYCTRLX('+'),GL_VK_PLUS_CTRL)
    KEYMACX(VK_OEM_PLUS, '+')
    KEYMACX(VK_ADD, '+')
    KEYMACX(VK_OEM_MINUS, '-')
    KEYMACX(VK_SUBTRACT, '-')
};

double mouseSpeedX = 8; // some speed multiplier, just by testing this at my own setup, maybe not globally usable
extern bool quit;

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SETFOCUS: {
            hasFocusX = true;
        } break;
        case WM_KILLFOCUS: {
            hasFocusX = false;
        } break;
        case WM_CLOSE:
        case WM_QUIT: {
            quit = true;
        } break;
        case WM_SIZE: {
            RECT rect; GetClientRect(hWnd, &rect);
            HBRUSH brush = CreateSolidBrush(0x00000000); FillRect(hDC, &rect, brush); DeleteObject(brush);
        } break;
        case WM_KEYDOWN: {
            // this is not implemented 100% correct (I didn't intend a Windows port in the first place)
            GLboolean shiftKey, ctrlKey, altKey;
            glSpecialKeysX(&shiftKey, &ctrlKey, &altKey); // not right to use this here
            bool found = false;
            for (int i = 0; i < SPECIALKEYCOUNTX; i++) {
                unsigned int source = specialKeysX[i * 2 + 0];
                unsigned int dest = specialKeysX[i * 2 + 1];
                unsigned int sourcevk = source & 0x1fffffff;
                if (wParam == sourcevk) {
                    GLboolean mshift = source & MOD_SHIFTX ? GL_TRUE : GL_FALSE;
                    GLboolean mctrl = source & MOD_CTRLX ? GL_TRUE : GL_FALSE;
                    GLboolean malt = source & MOD_ALTX ? GL_TRUE : GL_FALSE;
                    if (source == sourcevk || (shiftKey == mshift && ctrlKey == mctrl && altKey == malt)) {
                        keyboardBuffer[keyboardBufferWrite % KEYBOARDBUFFERSIZE] = dest;
                        keyboardBufferWrite = (keyboardBufferWrite + 1) % KEYBOARDBUFFERSIZE;
                        found = true; 
                        break;
                    }
                }
            }
            if (!found) {
                BYTE keyState[256];
                if (GetKeyboardState(keyState)) {
                    UINT scanCode = (lParam >> 16) & 0xff;
                    WCHAR buffer[5] = { 0 };
                    int count = ToUnicode((UINT)wParam, scanCode, keyState, buffer, 4, 0);
                    for (int i = 0; i < count; i++) {
                        WCHAR b = buffer[i];
                        if (b < 0x80) {
                            keyboardBuffer[keyboardBufferWrite % KEYBOARDBUFFERSIZE] = b;
                            keyboardBufferWrite = (keyboardBufferWrite + 1) % KEYBOARDBUFFERSIZE;
                        }
                    }
                }
            }
        } break;
        case WM_CHAR: {
            //keyboardBuffer[keyboardBufferWrite % KEYBOARDBUFFERSIZE] = (unsigned int)wParam;
            //keyboardBufferWrite = (keyboardBufferWrite + 1) % KEYBOARDBUFFERSIZE;
        } break;
        case WM_INPUT: {
            RAWINPUT raw;
            UINT size = sizeof(raw);
            if (GetRawInputData((HRAWINPUT)lParam, RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) == size) {
                if (raw.header.dwType == RIM_TYPEMOUSE) {
                    LONG dx = raw.data.mouse.lLastX;
                    LONG dy = raw.data.mouse.lLastY;
                    mouseDeltaX_X = dx * mouseSpeedX;
                    mouseDeltaY_X = dy * mouseSpeedX;
                    if (IsWindow(hwnd)) { // not reliable enough the cursor could move out of the window anyways
                        RECT rect;
                        if (GetClientRect(hwnd, &rect)) {
                            int centerX = (rect.right - rect.left) / 2;
                            int centerY = (rect.bottom - rect.top) / 2;
                            POINT pt = { centerX, centerY };
                            if (ClientToScreen(hwnd, &pt)) {
                                if (captureMouse) SetCursorPos(pt.x, pt.y);
                            }
                        }
                    }
                }
            }
        } break;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

bool initOtherPlatform() {
    WNDCLASS wc = { 0 };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = L"WypaWNDClass";
    RegisterClass(&wc);
    int borderX = 150; int borderY = 150;
    int screenWidth = GetSystemMetrics(SM_CXSCREEN); int screenHeight = GetSystemMetrics(SM_CYSCREEN);
    // actually you could implement some upscaling (e.g. x2) here or use OpenMP to speed the program(crucial loops) up
    const int MAXWINSCREENWIDTH = 1920;
    const int MAXWINSCREENHEIGHT= 1080;
    if (screenWidth > MAXWINSCREENWIDTH) screenWidth = MAXWINSCREENWIDTH;
    if (screenHeight > MAXWINSCREENHEIGHT) screenHeight = MAXWINSCREENHEIGHT;
    main_window_xres = screenWidth - borderX; main_window_yres = screenHeight - borderY;
    bmi.bmiHeader.biWidth = main_window_xres; bmi.bmiHeader.biHeight = -(LONG)main_window_yres;
    screenSettings.dmPelsWidth = main_window_xres;screenSettings.dmPelsHeight = main_window_yres;
    aspectRatio = (double)main_window_xres / main_window_yres;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    LONG st = (WS_VISIBLE | WS_OVERLAPPEDWINDOW) & (~WS_THICKFRAME) & (~WS_MAXIMIZEBOX);
    RECT r = { 0,0,(LONG)main_window_xres,(LONG)main_window_yres }; if (AdjustWindowRect(&r, st, FALSE)) { ; }
    int w2 = r.right - r.left; int h2 = r.bottom - r.top;
    hWnd = CreateWindowEx(WS_EX_APPWINDOW | WS_EX_WINDOWEDGE, L"WypaWNDClass", L"WYPA", st, (screenWidth-w2) / 2, (screenHeight - h2) / 2, w2, h2, NULL, NULL, wc.hInstance, NULL);
    hDC = GetDC(hWnd);
    RAWINPUTDEVICE rid;
    rid.usUsagePage = 0x01;
    rid.usUsage = 0x02;
    rid.dwFlags = RIDEV_INPUTSINK;
    rid.hwndTarget = hWnd;
    RegisterRawInputDevices(&rid, 1, sizeof(rid));
    lastMX = captureMouse; ShowCursor(!lastMX);
    ShowWindow(hWnd, SW_SHOW);
    SetForegroundWindow(hWnd);
    SetFocus(hWnd);
    glSetSecondsCallback(glSecondsX);
    glSetSetTimeCallback(glSetTimeX);
    glSetNextKeyCallback(glNextKeyX);
    glSetNextMouseDeltaCallback(glNextMouseDeltaX);
    glSetMouseButtonsCallback(glMouseButtonsX);
    glSetSpecialKeysCallback(glSpecialKeysX);
    glSetRefreshNotification(glRefreshX);
    glSetDoneNotification(glDoneX);
    int w = main_window_xres; int h = main_window_yres;
    frameBufferX = (unsigned int*)malloc(w * h * sizeof(unsigned int)); depthBufferX = (float*)malloc(w * h * sizeof(float));
    glDirect(frameBufferX, depthBufferX, NULL, w, h);
    return true;
}

#else // _WIN32

#include <time.h>
#ifdef __DJGPP__
#include <sys/nearptr.h>
#endif // __DJGPP__
#include <dos.h>
#include <string.h>
unsigned short oldMode;
void setDosBiosGraphicsMode(unsigned short mode) {union REGS regs; memset(&regs,0,sizeof(regs)); regs.w.ax = mode; int386(0x10, &regs, &regs);}
unsigned short getDosBiosGraphicsMode() {union REGS regs; memset(&regs,0,sizeof(regs)); regs.w.ax = 0x0f00; int386(0x10, &regs, &regs); return regs.h.al;}
GLdouble glStartClockX;
GLdouble glSecondsX() {return (GLdouble)(clock() - glStartClockX) / CLOCKS_PER_SEC;}
GLvoid glSetTimeX(GLdouble seconds) {glStartClockX = clock() - seconds * CLOCKS_PER_SEC;}
#ifdef __WATCOMC__
GLuint int16_1x();
#pragma aux int16_1x="mov ah,0x01""int 0x16""jz do""mov eax,0""jmp dont""do:""mov eax,1""dont:" value[eax] modify[eax ebx ecx edx]
#endif
#ifdef __DJGPP__
GLuint int16_1x() {
  GLuint ret;
  __asm__ __volatile__("\tmovb $1,%%ah\n""\tint $0x16\n""\tjz 1f\n""\tmovl $0,%%eax\n""\tjmp 2f\n""1:\n""\tmovl $1,%%eax\n""2:\n" : "=a" (ret));
  return ret;
}
#endif
// some special keys like GL_VK_UP and so on must also be supported (look into hotkeys.hpp for instance)
GLushort glNextKeyX() {if (int16_1x()) return 0; union REGS regs; memset(&regs,0,sizeof(regs)); regs.w.ax = 0x0000; int386(0x16, &regs, &regs); int k = regs.w.ax; if ((k & 0xff) != 0x00) k &= 0xff; return (GLushort)k;}
GLvoid glSetMousePosX(GLint x, GLint y) {union REGS regs; memset(&regs,0,sizeof(regs)); regs.w.ax = 0x04; regs.w.cx = (uint16_t)(x & 0xffff); regs.w.dx = (uint16_t)(y & 0xffff); int386(0x33, &regs, &regs);}
int glMouseX_ = 0, glMouseY_ = 0, glLastMouseX_ = 0, glLastMouseY_ = 0;
GLvoid glNextMouseDeltaX(GLdouble *deltaX, GLdouble *deltaY) {
  union REGS regs; memset(&regs,0,sizeof(regs)); regs.w.ax = 0x03; int386(0x33, &regs, &regs); glLastMouseX_ = glMouseX_; glLastMouseY_ = glMouseY_;
  glMouseX_ = regs.w.cx & 0xffff; glMouseY_ = regs.w.dx & 0xffff; *deltaX = glMouseX_ - glLastMouseX_; *deltaY = glMouseY_ - glLastMouseY_;
  glSetMousePosX(320/2, 200/2); glMouseX_ = 320/2; glMouseY_ = 200/2;
}
GLushort glMouseButtonsX() {union REGS regs; memset(&regs,0,sizeof(regs)); regs.w.ax = 0x03; int386(0x33, &regs, &regs); return (GLushort)(regs.w.bx & 0xffff);}
GLvoid glSpecialKeysX(GLboolean *shiftKey, GLboolean *ctrlKey, GLboolean *altKey) {
  union REGS regs; memset(&regs,0,sizeof(regs)); regs.w.ax = 0x0200; int386(0x16, &regs, &regs); uint8_t keyState = (uint8_t)(regs.w.ax & 0xff);
  *shiftKey = ((keyState & 0x03) != 0) ? GL_TRUE : GL_FALSE; *ctrlKey = ((keyState & 0x04) != 0) ? GL_TRUE : GL_FALSE; *altKey = ((keyState & 0x08) != 0) ? GL_TRUE : GL_FALSE;
}
GLvoid glRefreshX() {
#ifdef __DJGPP__
    __djgpp_nearptr_enable(); for (int y = 0; y < 200; y++) { for (int x = 0; x < 320; x++) {
      unsigned int col = glFrameBuffer[x*glFrameBufferWidth/320+(y*glFrameBufferHeight/200)*glFrameBufferWidth]; unsigned int r = col & 255; unsigned int g = (col>>8) & 255; unsigned int b = (col >>16) & 255;
      ((unsigned char*)(0xa0000+__djgpp_conventional_base))[x+y*320] = (unsigned char)((r+g+b)/3/16+16);
    }} __djgpp_nearptr_disable();
#endif // __DJGPP__
#ifdef __WATCOMC__
    for (int y = 0; y < 200; y++) { for (int x = 0; x < 320; x++) {
      unsigned int col = glFrameBuffer[x*glFrameBufferWidth/320+(y*glFrameBufferHeight/200)*glFrameBufferWidth]; unsigned int r = col & 255; unsigned int g = (col>>8) & 255; unsigned int b = (col >>16) & 255;
      ((unsigned char*)0xa0000)[x+y*320] = (unsigned char)((r+g+b)/3/16+16);
    }}
#endif // __WATCOMC__
}
unsigned int *frameBufferX = NULL;
float *depthBufferX = NULL;
GLvoid glDoneX() {
  setDosBiosGraphicsMode(oldMode); 
  if (frameBufferX != NULL) {free(frameBufferX); frameBufferX = NULL;}
  if (depthBufferX != NULL) {free(depthBufferX); depthBufferX = NULL;}
}
//
bool initOtherPlatform() {
  glSetSecondsCallback(glSecondsX);
  glSetSetTimeCallback(glSetTimeX);
  glSetNextKeyCallback(glNextKeyX);
  glSetNextMouseDeltaCallback(glNextMouseDeltaX);
  glSetMouseButtonsCallback(glMouseButtonsX);
  glSetSpecialKeysCallback(glSpecialKeysX);
  glSetRefreshNotification(glRefreshX);
  glSetDoneNotification(glDoneX);
  int w = main_window_xres; int h = main_window_yres;
  frameBufferX = (unsigned int*)malloc(w*h*sizeof(unsigned int)); depthBufferX = (float*)malloc(w*h*sizeof(float));
  glDirect(frameBufferX, depthBufferX, NULL, w, h); oldMode = getDosBiosGraphicsMode(); setDosBiosGraphicsMode(0x13);
  return true;
}
#endif //_WIN32
#endif //OTHERPLATFORM
//--
