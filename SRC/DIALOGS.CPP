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
#include "STL/GL.H"
#include "IMGUI/IMGUIGL.HPP"
#include "CONFIG.HPP"
#include "DIALOGS.HPP"
#include "LAYERS.HPP"
#include "SVG.HPP"
#include "SERIALZE.HPP"
#include "HOTKEYS.HPP"
#include "UNDO.HPP"
#include "FILTER.HPP"
#include "COLORFLD.HPP"
#include "TOOLBAR.HPP"
#include "GALLERY.HPP"
#include "TEXT.HPP"
#include <math.h>
#include "STL/STBIMGWR.HPP" // to patch SRGB gamma for PNG writes
#include "TOOLS.HPP"
#include "LAYERV.HPP"

bool reOpen = false;
bool dialogNoMove = false;

#define DIALOGSTART(__name__) static int keyboardFocusNew = 0; UNUSED(keyboardFocusNew); static bool openItNextTime = false;  if (openIt) {openItNextTime = true; keyboardFocusNew = 2; return;}  if (openItNextTime) {openItNextTime = false; ImGui::OpenPopup(__name__); } ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(0,0,0,1)); ImGui::GetStyle().Colors[ImGuiCol_Text] = ImVec4(1,1,1,1); if (ImGui::BeginPopupModal(__name__,NULL,ImGuiWindowFlags_AlwaysAutoResize|(dialogNoMove?ImGuiWindowFlags_NoMove:0))) { ImGui::GetStyle().Colors[ImGuiCol_Text] = ImVec4(0,0,0,1); ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.4f,0.4f,0.4f,1));disableNativeInput();
#define DIALOGEND() ImGui::PopStyleColor(); ImGui::EndPopup();} ImGui::PopStyleColor();
#define DIALOGKEYSHERE() {if (keyboardFocusNew>0) {keyboardFocusNew--;ImGui::SetKeyboardFocusHere();}}

bool roundButton(const char *name, bool enabled);
void flashCurrentLayers();

unsigned int previewTexture = 0;
const unsigned int previewWidth = 64;
const unsigned int previewHeight = 64;
unsigned int preview[previewWidth*previewHeight];
double previewAspect = 1;

String dialogShortPath;
String dialogLongFileName;


void updatePreview() {
  glBindTexture(GL_TEXTURE_2D,previewTexture);
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA, previewWidth, previewHeight, 0, GL_RGBA, GL_BYTE, preview);
  glBindTexture(GL_TEXTURE_2D,0);
}

void clearPreview() {
  for (int y = 0; y < (int)previewHeight; y++) {
    for (int x = 0; x < (int)previewWidth; x++) {
      preview[x+y*previewWidth] = 0x40000000;
    }
  }
  previewAspect = 1;
  updatePreview();
}

void showCanvasPreviewToolTip(Canvas *canvas) {
  if (!showToolTips) return;
  if (ImGui::IsItemHovered()) {
    for (int y = 0; y < (int)previewHeight; y++) {
      int sy = (y*canvas->height)/previewHeight;
      for (int x = 0; x < (int)previewWidth; x++) {
        int sx = (x*canvas->width)/previewWidth;
        preview[x+y*previewWidth] = canvas->pixels[sx+sy*canvas->width];
      }
    }
    previewAspect = (double)canvas->width/(canvas->height != 0 ? canvas->height : 1);
    if (previewAspect == 0) previewAspect = 1;
    updatePreview();
    ImGui::BeginTooltip();
    ImGui::Image((ImTextureID)previewTexture,ImVec2((float)previewWidth,(float)(previewHeight/previewAspect)));
    ImGui::EndTooltip();
  }
}

void noUndoMessage() {
  static double k = 0; k += timeDelta*2; k = fmod(k,100);
  int t = (int)k;
  ImGui::TextColored(ImVec4(1,0,0,(float)((t & 1)*0.5+0.5)),"Be aware that there is no <undo> for this!!");
}

GLuint dialogPreviewTexture[2] = {0,0};
int dialogPreviewTextureWidth = 100;
int dialogPreviewTextureHeight = 100;

GLuint dotTextures16x16[4] = {0,0,0,0};

#define PICTURECOMMENTMAX 256
char *tempCommentBuffer = NULL; // [PICTURECOMMENTMAX];

void initDialogs() {
  tempCommentBuffer = new char[PICTURECOMMENTMAX];

  glGenTextures(1,&previewTexture);
  glBindTexture(GL_TEXTURE_2D,previewTexture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  clearPreview();
  glBindTexture(GL_TEXTURE_2D,0);

  for (int i = 0; i < 2; i++) {
    glGenTextures(1,&dialogPreviewTexture[i]);
    glBindTexture(GL_TEXTURE_2D,dialogPreviewTexture[i]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,0);
  }

  unsigned int *dots = new unsigned int[16*16];
  for (int i2 = 0; i2 < 4; i2++) {
    glGenTextures(1,&dotTextures16x16[i2]);
    glBindTexture(GL_TEXTURE_2D,dotTextures16x16[i2]);
    for (int y = 0; y < 16; y++) {
      for (int x = 0; x < 16; x++) {
        bool on = ((x & 1) + (y & 1)*2) == i2;
        dots[x + y*16] = on ? 0xffffffff : 0x00000000;
      }
    }
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA, 16, 16, 0, GL_RGBA, GL_BYTE, dots);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,0);
  }
  delete[] dots;
}

void freeDialogs() {
  delete[] tempCommentBuffer; tempCommentBuffer = 0;
  glDeleteTextures(1, &previewTexture);
  for (int i = 0; i < 2; i++) {
    glDeleteTextures(1, &dialogPreviewTexture[i]);
  }
  for (int i2 = 0; i2 < 4; i2++) {
    glDeleteTextures(1,&dotTextures16x16[i2]);
  }
}

bool dialogLoadSaveOff = false;

void dialogs() {
  dialogCanvas(false);
  dialogExpandShrinkSelection(false);
  dialogImageResize(false);
  if (!dialogLoadSaveOff) {dialogLoadSave(false,DIALOG_NONE);} dialogLoadSaveOff = false;
  dialogDeletePicture(false);
  dialogDeleteAllPictures(false);
  dialogAddLayer(false);
  dialogDeleteLayers(false);
  dialogSelectByAlpha(false);
  dialogBakeLayers(false);
  dialogNewImage(false);
  dialogGetLayersFromPicture(false);
  dialogUpdateLayer(false);
  dialogAbout(false);
  dialogDocumentation(false);
  dialogNewHere(false);
  dialogWhatFor(false);
  dialogFlaws(false);
  dialogSuite(false);
  dialogExit(false);
  dialogDuplicate(false);
  dialogMergeDown(false);
  dialogCropByCanvas(false);
  dialogInsertSVG(false,0,0);
  dialogExportLayersRaw(false);
  dialogPictureInfo(false);
  dialogGradiationCurves(false);
  dialogColorBalance(false);
  dialogBlur(false);
  dialogPixelate(false);
  dialogGlow(false);
  dialogEmboss(false);
  dialogHotkeys(false);
  dialogContrastAndBrightness(false);
  dialogColorMatrix(false);
  dialogQuantizePalette(false);
  dialogExtrudeSelection(false);
  dialogKeying(false);
  dialogMonitorGamma(false);
  dialogInsertTileMapLayer(false);
  dialogImportFolder(false);
  dialogPixelArtInflate(false);
  dialogClahe(false);
  dialogSchraffur(false);
  dialogCache(false);
  dialogCheckerboard(false);
  dialogFontGlyphs(false, NULL);
  dialogCopyPasteLoadedText(false);
  dialogEditText(false);
  dialogDisplacementMap(false);
  dialogResizeLayerByRepetition(false);
  dialogTurnToOutline(false);
  dialogHalftone(false);
  dialogSprinkled(false);
  dialogSprinkleBlackWhite(false);
  dialogComic(false);
  dialogMedianize(false);
  dialogSegmentation(false);
  dialogFileInfo(false);
  dialogFindFile(false, NULL, NULL);
  dialogBlackAndWhiteCurves(false);
  dialogVoronoi(false);
  dialogSetColorComponents(false);
  dialogHatcherize(false);
  dialogFisheye(false);
  dialogWaterdrop(false);
  dialogTileDistortion(false);
  dialogDistortion(false);
  dialogFlatNoise(false);
  dialogNonMaximumSupressionPoints(false);
  dialogEditTextFile(false);
  dialogSettings(false);
  dialogTemperature(false);
  dialogPaletteTransfer(false);
  dialogHoughLines(false);
  dialogLayerModes(false);
  dialogQuadtree(false);
  dialogZoomLayers(false);
}

void drawDialogs() {
  ImGui::SetNextWindowPos(ImVec2((float)(main_window_xres-64),0));
  ImGui::Begin("DRAWDIALOGS", NULL, ImVec2(0,0),0.0,FROZENWINDOW);
  dialogs();
  ImGui::End();
  errorWindow(false);
}

void dialogAbout(bool openIt) {
  String buildType = "Unknown";
#ifdef __WATCOMC__
  buildType = "WATCOMC"+String::fromInt(__WATCOMC__);
#endif
#ifdef __DJGPP__
  buildType = "DJGPP"+String::fromInt(__DJGPP__);
#endif
  DIALOGSTART("About")
  ImGui::Text(
    "WYPA - A SIMPLE PAINT PROGRAM FOR DOS\n"
    "------------------------------------\n"
    "Started in early 2026 including\n"
    "almost all code and design by\n"
    "Stefan Mader of Puls4r\n"
    "------------------------------------\n"
    "Source is released under the most\n"
    "common: MIT License. (open source)\n"
    "------------------------------------\n"
    "Build date: " __DATE__ "\n"
    "Build time: " __TIME__ "\n"
    "Build type: %s\n"
    "------------------------------------\n"
    "Version: %d.%02d\n"
    " \"%s\"\n"
    "------------------------------------\n"
    "Wypa is not coded very \"good\".\n"
    "It's just a proof of concept, since there\n"
    "where almost no other options to paint\n"
    "in high resolutions with true color and\n"
    "the current 16:9 monitors on DOS.\n"
    "------------------------------------\n"
    "Actually it's more sort of a game creation\n"
    "helper. You e.g. even can do tilemaps\n"
    "(even isometric ones) with it.\n"
    "------------------------------------\n"
    "This program is freeware.\n"
    "------------------------------------\n"
    "Newest version to be found here:\n"
    "www.github.com/kosmonautdnb/wypa\n"
  , buildType.c_str(), version / 100, version % 100, versionDesc
  );
  ImGui::Separator();
  if (ImGui::Button("Close##DIALOGABOUTCLOSE")) {
    ImGui::CloseCurrentPopup();
  }
  DIALOGEND()
}

#ifdef INTERNALDOCU
#define _N_ "_"
const char *docuString = 
#include "../DATA/DOCU.DC2"
;
#endif

void dialogDocumentation(bool openIt) {
#define FILTERNAMEMAX2 16
  static Array<unsigned char> docu;
  static char filter[FILTERNAMEMAX2];
  static int index = 0;
  static Array<bool> lineIsOpen;
  if (openIt) {
    sprintf(filter,"%s","");
    lineIsOpen.clear();
#ifndef INTERNALDOCU
    if (docu.empty()) {
      getFileArray(&docu,fromLocalFileName("./DATA/DOCU.DC2"));
      char lc = 0;
      bool inLine = false;
      for (int i = 0; i < (int)docu.size(); i++) {
        char c = (char)docu[i];
        if (c == '"' && lc != '\\') {
          inLine = !inLine;
          docu.erase(i,1);
          i--;
        } else {
          if (c == '"' && lc == '\\') {
            if (i > 0) {i--; docu.erase(i,1);}
          } else {
            if (c == '_' && lc == 'N') {
            } else {
              if (!inLine) {
                docu.erase(i,1);
                i--;
              }
            }
          }
        }
        lc = c;
      }
    }
#endif
    index = 0;
  }
#ifndef INTERNALDOCU
  if (docu.empty()) {
    DIALOGSTART("Tiny documentation not found")
    ImGui::TextColored(ImVec4(1,0,0,1),"The documentation was not found in path");
    ImGui::TextColored(ImVec4(1,0,0,1),"%s",fromLocalFileName("./DATA/DOCU.DC2").c_str());
    if (ImGui::Button("Close##DIALOGDOCUMENTATIONCLOSENOTFOUND")) {
      ImGui::CloseCurrentPopup();
    }
    DIALOGEND()
    return;
  }
  const char *docuString = (char*)(&(docu[0]));
#endif

  DIALOGSTART("Tiny documentation")
  bool toFirst = false;
  SVG *svg = &svgs["search"];ImGui::Image((ImTextureID)svg->glHandle,ImVec2((float)svg->w,(float)svg->h));ImGui::SameLine(); DIALOGKEYSHERE(); if (ImGui::InputText("##DIALOGDOCUMENTATIONFILTER",filter,FILTERNAMEMAX2)) {toFirst = true; index = 0;}

  ImGui::SameLine();
  if (ImGui::Button("Collapse all##DIALOGDOCUMENTATIONCOLLAPSEALL")) {
    for (int i = 0; i < (int)lineIsOpen.size(); i++) lineIsOpen[i] = false;
  }
  ImGui::SameLine();
  if (ImGui::Button("Open all##DIALOGDOCUMENTATIONOPENALL") || strlen(filter) != 0) {
    for (int i = 0; i < (int)lineIsOpen.size(); i++) lineIsOpen[i] = true;
  }

  int width = 101*7;
  int height = main_window_yres/2;
  ImGui::Text("The documentation maybe, or is more or less incorrect, but wth.");
  ImGui::Text("This docu is done by a german, so don't be too angry");
  ImGui::Text("about the style/content.");
  ImGui::Separator();
  ImGui::BeginChild("DIALOGDOCUMENTATIONCHILD",ImVec2((float)width,(float)height));
  if (currentKey == GL_VK_PAGEDOWN) ImGui::SetScrollY((float)(ImGui::GetScrollY()+height*0.75));
  if (currentKey == GL_VK_PAGEUP) ImGui::SetScrollY((float)(ImGui::GetScrollY()-height*0.75));
  if (currentKey == GL_VK_F3) {index++; toFirst = true;}
  const char *s = docuString;
  String currentLine = "";
  int indent = 0;
  int line = 0;
  Array<bool> openStack; 
  openStack.push_back(true);
  String filterLook = toLower(filter);
  int index2 = 0;
  while(*s != 0) {
    char c = *s;
    s++;
    if (c == '_') {
      if (line+1>(int)lineIsOpen.size()) {lineIsOpen.resize(line+1); lineIsOpen[line] = false;}
      bool thisIsOpen = openStack.back();
      if (currentLine.empty()) currentLine = " "; // for cursor
      if (!currentLine.empty()) {
        bool found = false; if ((!filterLook.empty()) && toLower(currentLine).find(filterLook)>=0) found = true;
        char d = currentLine.last(1)[0];
        bool isExpanding = false;
        ImVec2 cursor0 = ImGui::GetCursorScreenPos(); ImVec2 cursor = cursor0;
        ImGui::Text(""); ImGui::SetCursorScreenPos(cursor0); // for scrolling;
        cursor.x += indent * 10;
        //ImVec2 cursor1 = cursor;
        if (d == '{') {
          currentLine = currentLine.substr(0,currentLine.length()-1);
          indent++; openStack.push_back(lineIsOpen[line]);
          isExpanding = true;
        }
        if (d == '}') {
          currentLine = currentLine.substr(0,currentLine.length()-1);
          indent--; openStack.pop_back();
          if (currentLine.empty()) continue;
        }
        float expandSize = 1;
        int siz = (int)(ImGui::GetWindowFontSize()*(isExpanding?expandSize:1));
        ImVec2 a = ImGui::CalcTextSize(currentLine.c_str());
        a.x *= expandSize; a.y *= expandSize; a.x += cursor.x; a.y += cursor.y;

        if (thisIsOpen) {
          if (isExpanding) {
            ImGui::GetWindowDrawList()->AddRectFilled(cursor,a,0xff808080);
          }
          if (found) {
            ImGui::GetWindowDrawList()->AddRectFilled(cursor,a,index2==index?0xff8080ff:0xff0000ff);
          }
          ImGui::GetWindowDrawList()->AddText(ImGui::GetWindowFont(),(float)siz,ImVec2(cursor.x,cursor.y),0xff000000, currentLine.c_str());
          if (isExpanding) {
            if (ImGui::IsMouseHoveringRect(cursor,a)) {
              ImGui::GetWindowDrawList()->AddRectFilled(cursor,a,0x20ffffff);
              if (ImGui::IsMouseClicked(0)) {
                lineIsOpen[line] = !lineIsOpen[line];
              }
            }
          }
          cursor.x = cursor0.x; cursor.y = cursor0.y + siz; ImGui::SetCursorScreenPos(cursor);
        }
        if (found) {
          if (index2==index) {
            if (toFirst) {toFirst = false; ImGui::SetScrollPosHere();} 
          } 
          index2++;
        }
      }
      currentLine = "";
      line++;
    } else {
      currentLine += String::fromChar(c);
    }
  }
  ImGui::EndChild();
  ImGui::Separator();
  if (ImGui::Button("Close##DIALOGDOCUMENTATIONCLOSE")) {
    ImGui::CloseCurrentPopup();
  }
  DIALOGEND()
}

void dialogNewHere(bool openIt) {
  DIALOGSTART("If you are new here")
  ImGui::Text(
    "Wypa is pretty different to other\n"
    "paint programs. (e.g. undo is not possible anywhere)\n"
    "\n"
    "The most distinctive feature is,\n"
    "that layers mostly keep their\n"
    "original width and height.\n"
    "\n"
    "And that layers have each their\n"
    "own selection mask.\n"
    "\n"
    "So the most important thing to know is:\n"
    "You can press <ctrl> at switching of the active\n"
    "layer to copy the current layers selection to\n"
    "the new layer.\n"
    "\n"
    "Secondly use the '!' button to fit the layers to the picture (e.g. before merging).\n"
    "Merged layers have no undo.\n"
    "\n"
    "In the move tool you can use the right\n"
    "mouse button to rotate the layers.\n"
    "And the ctrl key to change the scaling of the layers.\n"
    "\n"
    "You have to load a font in order to bake texts.\n"
    "\n"
    "When selecting a polygon you can use the right mouse\n"
    "button to add a point (whilst having the left button pressed).\n"
    "\n"
    "If layers are baked, they lose their rotation and scaling.\n"
    "\n"
    "The alpha mode may get outlines/seams around the pixels.\n"
    "\n"
    "Please use a good DPMI host like the one from\n"
    "SBEMU 1.0.0-beta.5(2024-08-18) hdpmi32i.exe\n"
    "it provides around 4GB in WatcomC and DJGPP.\n"
    "\n"
    "Currently there is no forum for pictures that\n"
    "are done with Wypa or providing help on painting.\n"
    "\n"
    "Most color operations are done with the Postprocessing tool.\n"
    "\n"
    "When painting you may use the right mouse to get the current layer color.\n"
    "When painting with a pen you can press <ctrl> to erase instead of paint.\n"
    "\n"
    "You can use <ctrl> and <shift> (or both) when selecting things.\n"
    "In selection mode you can also use the right mouse to move the selection.\n"
    "\n"
    "You may have to use \"convert alpha to premul\" after loading external images.\n"
    "\n"
    "You can move the mouse by one pixel with the Numblock.\n"
    "In move mode you can also move with the Numblock.\n"
    "\n"
    "<Alt> and mouse pans the image plane.\n"
  );
  ImGui::Separator();
  if (ImGui::Button("Close##DIALOGNEWHERECLOSE")) {
    ImGui::CloseCurrentPopup();
  }
  DIALOGEND()
}

void dialogWhatFor(bool openIt) {
  DIALOGSTART("What's Wypa for?")
  ImGui::Text(
    "Wypa is just a simple paint program\n"
    "intended to create games on DOS.\n"
    "Mainly it's destination was pixelling for\n"
    "games, like doing tilemaps and simple\n"
    "graphics manipulations.\n"
    "On DOS there aren't other paint programs\n"
    "that do all of this kind of stuff currently.\n"
    "So be aware that Wypa is not a replacement\n"
    "for a propper graphics suite on other operating\n"
    "systems.\n"
  );
  ImGui::Separator();
  if (ImGui::Button("Close##DIALOGWHATFORCLOSE")) {
    ImGui::CloseCurrentPopup();
  }
  DIALOGEND()
}

void dialogFlaws(bool openIt) {
  DIALOGSTART("Flaws")
  ImGui::Text(
    "There are several more or less flaws in Wypa, which\n"
    "are maybe not found in professional graphic programs.\n"
    "Keep in mind that Wypa is more some sort of an \"inhouse\"\n"
    "tool.\n"
    "\n"
    "Here the most important ones:\n"
    "\n"
    "1. After merging a layer you don't have an undo operation\n"
    "   which recreates the upper layer(s) again. Thus be very\n"
    "   careful with merging of layers.\n"
    "2. If you merge or bake layers and aren't on strict pixel\n"
    "   boundaries or have larger/smaller layers. You may\n"
    "   lose some pixel information. The \"!\" button prevents\n"
    "   this in most cases. The flaw exists because Wypa can't\n"
    "   display shrinked/enlarged layers like they are merged\n"
    "   later by 100 percent.\n"
    "3. If you don't use the post processing tool for color grading\n"
    "   you may lose bits of color information when doing this again and again.\n"
    "   This is because Wypa handles layers internally as integer32\n"
    "   as opposed to floats.\n"
    "4. Wypa is slow because it works 100 percent on the CPU and not GPU\n"
    "   and it only uses one single core of your processor.\n"
    "   And it doesn't use SIMD (single instruction multiple data) extensions.\n"
    "5. On DOS you need a lot of memory. There is a HDMPI32I.EXE driver to\n"
    "   be found in the repository. It's from SBEMU. It should provide enough\n"
    "   memory for large graphics and edits, if your machine intrinsically has\n"
    "   a lot of memory. This memory can be accessed with it by DOS.\n"
    "   Maybe look into the TinyDocumentation/FreeDOS for explanations.\n"
    "6. Again: Undo is very limited (due to memory) and not all actions have an undo.\n"
    "7. You need a very fast DOS based PC. Maybe above 1600Mhz will already work well.\n"
    "   atleast a compile with the latest DJGPP should do.\n"
    "\n"
    "!!!Memory consumption is exceedingly high with undo functionality and e.g. 1920x1080\n"
    "pictures. Currently there is no workaround for that and you would be good to have\n"
    "a good DPMI (Dos) Host with around 200Mb of memory accessible for that like HDPMI32I.exe!!!\n"
    "If you disable undo, maybe you can get it to work well with around 128Mb for 1920x1080 already.\n"
    "\n"
    "I already worked with Wypa some longer times and am not aware of really critical flaws here.\n"
    "(I have a fast PC and somehow atleast 1GB of memory accessible in DOS.)\n"
  );
  ImGui::Separator();
  if (ImGui::Button("Close##DIALOGWHATFORCLOSE")) {
    ImGui::CloseCurrentPopup();
  }
  DIALOGEND()
}

void dialogSuite(bool openIt) {
  DIALOGSTART("Puls4r game creation suite")
  ImGui::Text(
    "This little freeware program is brought to you by\n"
    "Puls4r\n"
    "\n"
    "Puls4r started originally as C16 and C64 and Plus/4\n"
    "game creation company.\n"
    "\n"
    "With the need to migrate to FreeDOS from Windows 10\n"
    "we where missing the tools available on Windows.\n"
    "Mainly the tools to create games.\n"
    "\n"
    "Currently there are two tools for the creation of games\n"
    "available for DOS from Puls4r.\n"
    "\n"
    "The first one is \"SWIFE\" a 3D object placement tool.\n"
    "With \"SWIFE\" you can take 3D objects from the internet\n"
    "and create a 3D scene by placing and manipulating these\n"
    "objects. By this you can create 3D worlds for your DOS\n"
    "3D games.\n"
    "\n"
    "The second one is \"WYPA\" a multi feature paint program\n"
    "for DOS. It's the tool you are currently running on your\n"
    "computer.\n"
    "\n"
    "It's highly likely that more DOS based game creation tools\n"
    "will follow in this \"Suite\".\n"
    "\n"
    "Puls4r (coder: Stefan Mader) also provided WatcomGL.\n"
    "A basic 3D graphics library for DJGPP/WATCOMC which let's\n"
    "you do most of the stuff early OpenGLs on other platforms\n"
    "where able to do. It's performant and is used as base for\n"
    "our programs like \"WYPA\"\n"
    "\n"
    "There is also a WatcomLibs project on github where you can\n"
    "find many libraries to do graphics/sound/fileformat etc..\n"
    "stuff on DOS/FreeDOS.\n"
  );
  ImGui::Separator();
  if (ImGui::Button("Close##DIALOGSUITECLOSE")) {
    ImGui::CloseCurrentPopup();
  }
  DIALOGEND()
}

void dialogMonitorGamma2(bool openIt) {
  DIALOGSTART("Monitor calibration")

  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(1,1,1,1)); 
  dialogLoadSaveOff = true; dialogLoadSave(false,DIALOG_NONE);
  ImGui::PopStyleColor();

  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1,1,1,1));
  ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.2f,0.2f,0.2f,1));
  ImGui::PushItemWidth(7*9);

  bool updateIt = false;

  ImGui::Separator();
  ImGui::Text("Monitor gamma"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGMONITORGAMMAGAMMA",&monitorGamma)) {updateIt = true;} else toolTip("The monitors luminance curve"); if (monitorGamma<0.0001f) monitorGamma = 0.0001f; if (monitorGamma>400) monitorGamma = 400;
  ImGui::Text("On a default operating system 1.0 is ~=2.2");
  ImGui::Separator();
  static bool useMonitorGammaInPngExports = false;
  ImGui::Text("PNG exports should contain monitor gamma info"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGMONITORGAMMAPNGEXPORTS",&useMonitorGammaInPngExports)) {;} else toolTip("If you need to use other tools/programs but the same monitor.");
  imgWritePNGGamma = useMonitorGammaInPngExports ? 1.0/(2.2*(monitorGamma==0?1:monitorGamma)) : 1.0/2.2;
  ImGui::Separator();
  ImGui::Text("Min red"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGMONITORGAMMAMINR",&monitorMin[0])) {updateIt = true;} else toolTip("The value where to start with red (so to say black)");
  ImGui::SameLine();ImGui::Text("Max red"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGMONITORGAMMAMAXR",&monitorMax[0])) {updateIt = true;} else toolTip("The value of full red visibility");
  ImGui::Text("Min green"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGMONITORGAMMAMING",&monitorMin[1])) {updateIt = true;} else toolTip("The value where to start with green (so to say black)");
  ImGui::SameLine();ImGui::Text("Max green"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGMONITORGAMMAMAXG",&monitorMax[1])) {updateIt = true;} else toolTip("The value of full green visibility");
  ImGui::Text("Min blue"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGMONITORGAMMAMINB",&monitorMin[2])) {updateIt = true;} else toolTip("The value where to start with blue (so to say black)");
  ImGui::SameLine();ImGui::Text("Max blue"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGMONITORGAMMAMAXB",&monitorMax[2])) {updateIt = true;} else toolTip("The value of full blue visibility");
  for (int k = 0; k < 3; k++) {
    if (monitorMin[k] < -512) monitorMin[k] = -512;
    if (monitorMin[k] > 256) monitorMin[k] = 256;
    if (monitorMax[k] < 0) monitorMax[k] = 0;
    if (monitorMax[k] > 512) monitorMax[k] = 512;
  }
  ImGui::Separator();
  if (ImGui::Button("Reset##DIALOGMONITORGAMMARESET")) {
    monitorMin[0] = 0; monitorMin[1] = 0; monitorMin[2] = 0;
    monitorMax[0] = 255; monitorMax[1] = 255; monitorMax[2] = 255;
    monitorGamma = 1;
    updateIt = true;
  }
  ImGui::SameLine();  
  if (ImGui::Button("Load##DIALOGMONITORGAMMALOAD")) {
    dialogLoadSave(true,DIALOG_LOADCALIBRATION);
  }
  ImGui::SameLine();  
  if (ImGui::Button("Save##DIALOGMONITORGAMMASAVE")) {
    dialogLoadSave(true,DIALOG_SAVECALIBRATION);
  }
  ImGui::SameLine();
  static const char *lumaTexts[4] = {"NONE","RED","GREEN","BLUE"};
  static int channelForLuma = 0;
  ImGui::Text("For human eye by"); ImGui::SameLine();
  if (ImGui::Combo("##DIALOGMONITORGAMMALUMINANCE",&channelForLuma,lumaTexts,4)) {;}
  ImGui::Separator();

  if (updateIt) {
    updateIt = false;
    reGenMonitorGamma();
  }

  int border = 32;
  ImGui::BeginChild("DIALOGMONITORGAMMACHILD", ImVec2((float)(16*16+border*2),(float)(7*16+border*2)));
  ImVec2 cursor = ImGui::GetCursorScreenPos();
  cursor.x += border;
  cursor.y += border;
  float lumas[3]; lumas[0] = luminanceValues[0]; lumas[1] = luminanceValues[1]; lumas[2] = luminanceValues[2];
  switch(channelForLuma) {
    case 0: {lumas[0] = 1; lumas[1] = 1; lumas[2] = 1;} break;
    case 1:
    case 2:
    case 3: {
      float maxl = lumas[channelForLuma-1];
      if (maxl != 0) {lumas[0] /= maxl; lumas[1] /= maxl; lumas[2] /= maxl;}
      if (lumas[0]!=0) lumas[0] = 1.f / lumas[0];
      if (lumas[1]!=0) lumas[1] = 1.f / lumas[1];
      if (lumas[2]!=0) lumas[2] = 1.f / lumas[2];
    } break;
  }
  for (int y = 0; y < 7; y++) {
    float lr = lumas[0], lg = lumas[1], lb = lumas[2];
    if (channelForLuma == 0 || y<3 || y >= 6) {lr = lg = lb = 1;}
    for (int x = 0; x < 16; x++) {
      if (x != 0) ImGui::SameLine();
      float k = (float)x / 15.f;
      float r = (float)(y == 1 ? 1 : 0);
      float g = (float)(y == 2 ? 1 : 0);
      float b = (float)(y == 0 ? 1 : 0);
      r = (r * (1-k)) + k;
      g = (g * (1-k)) + k;
      b = (b * (1-k)) + k;
      if (y >= 3) {
        r = y == 4 ? k : 0;
        g = y == 5 ? k : 0;
        b = y == 3 ? k : 0;
      }
      if (y == 6) {r = g = b = k;}
      ImVec2 cursor2 = cursor;
      cursor2.x += x * 16;
      cursor2.y += y * 16;
      unsigned int col0 = getUIntColor(ImVec4(r,g,b,1));
      for (int j = 0; j < 4; j++) {
        ImGui::SetCursorScreenPos(cursor2);
        unsigned int col = gammaCorrect(col0,j & 1, (j / 2) & 1); ImVec4 cx = getImVec4Color(col);
        cx.x *= lr; cx.y *= lg; cx.z *= lb;
        ImGui::Image((ImTextureID)dotTextures16x16[j], ImVec2(16,16), ImVec2(0,0), ImVec2(1,1), cx);
        if ((j == 0) && ImGui::IsItemHovered()) {
          toolTip("#%02x%02x%02x", col0 & 255, (col0>>8) & 255, (col0>>16) & 255);
          if (showToolTips) {
            ImGui::BeginTooltip();
            ImVec2 c = ImGui::GetCursorScreenPos();
            for (int y2 = 0; y2 < 8; y2++) {
              for (int x2 = 0; x2 < 8; x2++) {
                if (x2 != 0) ImGui::SameLine();
                ImVec2 c2 = c;
                c2.x += x2 * 16;
                c2.y += y2 * 16;
                for (int j2 = 0; j2 < 4; j2++) {
                  ImGui::SetCursorScreenPos(c2);
                  unsigned int col2 = gammaCorrect(col0,j2 & 1, (j2 / 2) & 1); ImVec4 cx2 = getImVec4Color(col2);
                  //cx2.x *= lr; cx2.y *= lg; cx2.z *= lb; better no human eye correction here
                  ImGui::Image((ImTextureID)dotTextures16x16[j2], ImVec2(16,16), ImVec2(0,0), ImVec2(1,1), cx2);
                }
              }
            }
            ImGui::EndTooltip();
          }
        }
      }
    }
  }
  ImGui::EndChild();

  cursor = ImGui::GetCursorScreenPos();
  int w = 64, h = 64;
  int w2 = w * 10/15, h2 = h * 10/15;
  ImVec2 c2;
  for (int i = 0; i < 2+3; i++) {
    unsigned int col = 0xff000000; 
    switch(i) {
      case 0: {col = 0xff000000;} break;
      case 1: {col = 0xffffffff;} break;
      case 2: {col = 0xff0000ff;} break;
      case 3: {col = 0xff00ff00;} break;
      case 4: {col = 0xffff0000;} break;
    }
    ImGui::SetCursorScreenPos(cursor);
    ImGui::Image((ImTextureID)0, ImVec2((float)w, (float)h), ImVec2(0, 0), ImVec2(1, 1), getImVec4Color(col));
    c2 = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddRect(cursor, ImVec2(cursor.x+w,cursor.y+h), 0xff0000ff);
    ImGui::SetCursorScreenPos(ImVec2(cursor.x+(w-w2)/2,cursor.y+(h-h2)/2));
    col = gammaCorrect(col,0,0); ImGui::Image((ImTextureID)0, ImVec2((float)w2,(float)h2), ImVec2(0,0), ImVec2(1,1), getImVec4Color(col));
    cursor.x += w + 10;
  }   
  ImGui::SetCursorScreenPos(c2);

  if (ImGui::Button("Close##DIALOGMONITORGAMMACLOSE")) {
    ImGui::CloseCurrentPopup();
  }

  ImGui::PopItemWidth();
  ImGui::PopStyleColor();
  ImGui::PopStyleColor();
  DIALOGEND()
}

void dialogMonitorGamma(bool openIt) {
  ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0,0,0,1)); 
  float before = ImGui::GetStyle().WindowFillAlphaDefault; ImGui::GetStyle().WindowFillAlphaDefault = 1.f;
  dialogMonitorGamma2(openIt);
  ImGui::GetStyle().WindowFillAlphaDefault = before; 
  ImGui::PopStyleColor();
}
void dialogInsertTileMapLayer(bool openIt) {

  static char layerName[LAYERNAMEMAX];
  static int w = 128, h = 128;
  if (openIt) {
    static unsigned short counter = 0; counter++;
    sprintf(layerName,"Tilemap %d",counter);
  }

  DIALOGSTART("Insert tilemap layer")
  noUndoMessage();
  ImGui::Text("Layer name"); ImGui::SameLine(); DIALOGKEYSHERE(); ImGui::InputText("##DIALOGINSERTTILEMAPLAYERNAME",layerName,LAYERNAMEMAX); toolTip("The name of the tilemap layer");
  ImGui::PushItemWidth(64+16*2);
  ImGui::Text("Tilemap width"); ImGui::SameLine(); ImGui::InputInt("##DIALOGINSERTTILEMAPWIDTH",&w); toolTip("The width in tiles of the tilemap layer");
  ImGui::Text("Tilemap height"); ImGui::SameLine(); ImGui::InputInt("##DIALOGINSERTTILEMAPHEIGHT",&h); toolTip("The height in tiles of the tilemap layer");
  ImGui::PopItemWidth();
  if (w < 1) w = 1;
  if (h < 1) h = 1;
  if (ImGui::Button("Add tilemap##DIALOGINSERTTILEMAPADD")) {
    int pos = 0;
    for (int i = 0; i < (int)currentCanvas->layers.size(); i++) {
      if (currentCanvas->layers[i]->state.active || currentCanvas->layers[i]->state.selected) {pos = i; break;}
    }
    Layer *l = new Layer();
    l->init(w,h);
    l->setLayerPos(currentCanvas->canvasX0, currentCanvas->canvasY0);
    l->state.lockBits = LOCK_TILEMAP;
    l->type = LAYERTYPE_TILEMAP;
    l->tileSourceLayerId = currentCanvas->getActiveLayer() != NULL ? currentCanvas->getActiveLayer()->id : 0;
    sprintf(l->name,layerName);
    currentCanvas->insertLayer(l,pos);
    currentCanvas->setActiveLayer(pos);
    shouldUpdateAll = true;
    switchTool(TOOL_TILEMAP);
    ImGui::CloseCurrentPopup();
  } else toolTip("Create the tilemap and insert it above the first selected layer");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGINSERTTILEMAPLAYERCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't create a tilemap here");
  DIALOGEND()
}

int newWidth = -1;
int newHeight = -1;
char newLayerName[LAYERNAMEMAX];

void dialogImportFolder(bool openIt) {

  static char layerName[LAYERNAMEMAX];
  static int w = 512, h = 512;
  if (openIt) {
    static unsigned short counter = 0; counter++;
    newWidth = -1;
    newHeight = -1;
    sprintf(layerName,"Folder %d",counter);
  }

  DIALOGSTART("Insert folder layer")
  noUndoMessage();
  ImGui::Text("Layer name"); ImGui::SameLine();  DIALOGKEYSHERE(); ImGui::InputText("##DIALOGIMPORTFOLDERLAYERNAME",layerName,LAYERNAMEMAX); toolTip("The name of the layer");
  ImGui::PushItemWidth(64+16*2);
  ImGui::Text("Layer width"); ImGui::SameLine(); ImGui::InputInt("##DIALOGIMPORTFOLDERWIDTH",&w); toolTip("The width of the layer where the imported pictures are on");
  ImGui::Text("Layer height"); ImGui::SameLine(); ImGui::InputInt("##DIALOGIMPORTFOLDERHEIGHT",&h); toolTip("The height of the layer where the imported pictures are on");
  ImGui::PopItemWidth();
  if (w < 1) w = 1;
  if (h < 1) h = 1;
  if (ImGui::Button("Insert folder layer##DIALOGIMPORTFOLDERINSERT")) {
    newWidth = w; newHeight = h; sprintf(newLayerName,"%s",layerName);
    ImGui::CloseCurrentPopup();
    dialogLoadSave(true,DIALOG_IMPORTFOLDER);
  } else toolTip("Next select a folder for importing");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGIMPORTFOLDERCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't create a new layer here");
  DIALOGEND()
}

void dialogPixelArtInflate(bool openIt) {
  const int SCALING_TYPE_COUNT = 3;
  const char *scalingTypeNames[SCALING_TYPE_COUNT] = {"Eagle 2x","Epx 2x","SuperXBR 2x"};
  const char *scalingTypeDescs[SCALING_TYPE_COUNT] = {"Color preserving","Color preserving","Antialiasing"};
  static int scalingType = 0;
  if (openIt) {
  }
  DIALOGSTART("Pixelart inflate")
  ImGui::TextColored(ImVec4(1,0,0,1),"You may have to wait very long here.");
  ImGui::PushItemWidth(7*15);
  ImGui::Text("Type");ImGui::SameLine();ImGui::Combo("##DIALOGPIXELARTINFLATETYPE",&scalingType, scalingTypeNames, SCALING_TYPE_COUNT); toolTip("The type of pixel art scaling to apply");
  ImGui::PopItemWidth();
  ImGui::Text("%s",scalingTypeDescs[scalingType]);

  if (ImGui::Button("Apply##DIALOGPIXELARTINFLATEAPPLY")) {
    switch(scalingType) {
      case 0: {filterEagle();} break;
      case 1: {filterEpx();} break;
      case 2: {filterSuperXBR();} break;
    }
    ImGui::CloseCurrentPopup();
  } else toolTip("Inflate the picture");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGPIXELARTINFLATECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't scale the image");
  DIALOGEND()
}

void dialogClahe(bool openIt) {
  static float clahe = 1.5;
  static int cellSize = 16;
  if (openIt) {
  }
  DIALOGSTART("Clahe lighting")
  ImGui::PushItemWidth(7*9);
  ImGui::Text("Clahe damping"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGCLAHEVALUE",&clahe,0); toolTip("Lesser values add more light"); if (clahe < 0.05f) clahe = 0.05f; if (clahe > 4) clahe = 4;
  ImGui::Text("Clahe cell size"); ImGui::SameLine(); ImGui::InputInt("##DIALOGCLAHECELLSIZE",&cellSize,0,0); toolTip("The less the more positional difference in lighting"); if (cellSize < 8) cellSize = 8;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGCLAHEAPPLY")) {
    filterClahe(clahe, cellSize);
    ImGui::CloseCurrentPopup();
  } else toolTip("Apply the Clahe lighting effect");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGCLAHECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply Clahe");
  DIALOGEND()
}

void dialogSchraffur(bool openIt) {
  static float blackLinesWidth = 2;
  static float transparentLinesWidth = 4;
  static float angle = 60;
  static bool binary = false;
  if (openIt) {
  }
  DIALOGSTART("Hatching")
  ImGui::PushItemWidth(7*9);
  ImGui::Text("Black lines width"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGSCHRAFFURBLACKWIDTH",&blackLinesWidth); toolTip("How wide the black lines are in pixels"); if (blackLinesWidth<0) blackLinesWidth = 0;
  ImGui::Text("Transparent lines width"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGSCHRAFFURTRANSPARENTWIDTH",&transparentLinesWidth); toolTip("How wide the transparent lines are in pixels"); if (transparentLinesWidth<0) transparentLinesWidth = 0;
  ImGui::Text("Angle"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGSCHRAFFURANGLE",&angle); toolTip("The rotation of the hatching"); if (angle<0) angle = 0; if (angle>360) angle = 360;
  ImGui::Text("Binary"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSCHRAFFURBINARY",&binary); toolTip("No antialiasing if binary is on");

  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGSCHRAFFURAPPLY")) {
    filterSchraffur(blackLinesWidth, transparentLinesWidth, angle, binary);
    ImGui::CloseCurrentPopup();
  } else toolTip("Create a hatching image");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGSCHRAFFURCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't create a hatching image");
  DIALOGEND()
}

void dialogCache(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static int imageWidth = 0;
  static int imageHeight = 0;
  static int cacheFactor1 = 16;
  static int cacheFactor2 = 9;
  if (openIt) {
    imageWidth = l->width;
    imageHeight = l->height;
  }
  DIALOGSTART("Letterbox")
  ImGui::PushItemWidth(7*9);
  ImGui::Text("Cache image width %d",imageWidth); toolTip("How big is the reference frame in pixels (width)"); if (imageWidth<1) imageWidth = 1;
  ImGui::Text("Cache image height %d",imageHeight); toolTip("How big is the reference frame in pixels (height)"); if (imageHeight<1) imageHeight = 1;
  ImGui::Separator();
  ImGui::Text("Cache ratio"); ImGui::SameLine(); ImGui::InputInt("##DIALOGCACHEF1",&cacheFactor1,0,0); toolTip("First part of the ration e.g. 16 for (16:9)"); if (cacheFactor1<1) cacheFactor1 = 1;
  ImGui::SameLine();ImGui::Text(":"); ImGui::SameLine(); ImGui::InputInt("##DIALOGCACHEF2",&cacheFactor2,0,0); toolTip("Second part of the ration e.g. 9 for (16:9)"); if (cacheFactor2<1) cacheFactor2 = 1;
  double aspect1 = imageHeight != 0 ? (double)imageWidth/(double)imageHeight : 1;
  double aspect2 = cacheFactor1 != 0 ? (double)cacheFactor1/(double)cacheFactor2 : 1;
  double diff = aspect2 != 0 ? aspect1 / aspect2 : 1;
  int topBottom = (int)((imageHeight * diff - imageHeight)*0.5); topBottom = topBottom < 0 ? -topBottom : 0;
  int leftRight = (int)((imageWidth / diff  - imageWidth)*0.5); leftRight = leftRight < 0 ? -leftRight : 0;
  ImGui::Text("Top/bottom border:%d pixels",topBottom);
  ImGui::Text("Left/right border:%d pixels",leftRight);
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGCACHEAPPLY")) {
    filterCache(l, leftRight, topBottom, 0xff000000);
    ImGui::CloseCurrentPopup();
  } else toolTip("Create a cache");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGCACHECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't create a cache image");
  DIALOGEND()
}

void dialogCheckerboard(bool openIt) {
  static int cellWidth = 8;
  static int cellHeight = 8;
  static int offsetX = 0;
  static int offsetY = 0;
  if (openIt) {
  }
  DIALOGSTART("Checkerboard")
  ImGui::PushItemWidth(7*9);
  ImGui::Text("Cell width"); ImGui::SameLine(); ImGui::InputInt("##DIALOGCHECKERBOARDCELLWIDTH",&cellWidth,0,0); toolTip("One grid cell size in x"); if (cellWidth<1) cellWidth = 1;
  ImGui::SameLine();
  ImGui::Text("Cell height"); ImGui::SameLine(); ImGui::InputInt("##DIALOGCHECKERBOARDCELLHEIGHT",&cellHeight,0,0); toolTip("One grid cell size in y"); if (cellHeight<1) cellHeight = 1;
  ImGui::Text("Offset x"); ImGui::SameLine(); ImGui::InputInt("##DIALOGCHECKERBOARDCELLOFSX",&offsetX,0,0); toolTip("Grid position in x");
  ImGui::SameLine();
  ImGui::Text("Offset y"); ImGui::SameLine(); ImGui::InputInt("##DIALOGCHECKERBOARDCELLOFSY",&offsetY,0,0); toolTip("Grid position in y");
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGCHECKERBOARDAPPLY")) {
    filterCheckerboard(cellWidth, cellHeight, offsetX, offsetY);
    ImGui::CloseCurrentPopup();
  } else toolTip("Create a checkerboard");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGCHECKERBOARDCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't create a checkerboard");
  DIALOGEND()
}

void drawGlyph(FontSource *fontSource, Array<unsigned int> &img,int w, int h, int glyph, int gx, int gy, int gw, int gh) {
  if (fontSource == NULL) return;
  unsigned short p[2]; p[0] = (unsigned short)glyph; p[1] = 0; int w2,h2;

  float ar = 1; int x0,y0,x1,y1; float scale = fontSource->getScaleForPixelHeight((float)gh); float scaleX = scale, scaleY = scale; if (ar != 0) scaleX /= ar; fontSource->getBounds(p,scaleX,scaleY,x0,y0,x1,y1);
  w2 = x1 - x0; h2 = y1 - y0;

  double adjust = 1.0;
  if (w2 > gh) adjust = (double)gh/(w2+1);  
  if (h2 > gh) {double a = (double)gh/(h2+1); if (a < adjust) adjust = a;}
  GLuint texId = fontSource->createTexture(p, (int)(gh*adjust>1?gh*adjust:1), ar, w2, h2, 0xff000000, true);

  if (texId != 0) {
    for (int y = 0; y < gh; y++) {
      for (int x = 0; x < gw; x++) {
        int px = gx + x;
        int py = gy + y;
        if ((unsigned int)px < (unsigned int)w && (unsigned int)py < (unsigned int)h) {
          if (x < w2 && y < h2) {
            unsigned int col = *(glGetTexturePointer(texId)+x+y*w2);
            int grey = (col>>24) & 255;
            grey = 255-grey;
            img[px+py*w] = grey|(grey<<8)|(grey<<16)|0xff000000;
          }
          if (x == gw-1 || y == gh-1) {
            img[px+py*w] = 0xff808080;
          }
        }
      }
    }
    glDeleteTextures(1,&texId);
  }
}

void dialogFontGlyphs(bool openIt, const char *fontFileName) {
  static FontSource *fontSource = NULL;
  static int countX = 16;
  static bool rebuildGlyphs = false;
  static unsigned int glyphTexture = 0;
  static int glyphTextureWidth = 0;
  static int glyphTextureHeight = 0;
  if (openIt) {
    initStatusBar();
    if (fontSource != NULL) {delete fontSource; fontSource = NULL;}
    if (glyphTexture != 0) {glDeleteTextures(1,&glyphTexture); glyphTexture = 0;}
    Array<unsigned char> *fontData = new Array<unsigned char>();
    getFileArray(fontData, fontFileName);
    if (!fontData->empty()) {
      fontSource = new FontSource(fontData, fontFileName);
    } else {
      delete fontData;
    }
    rebuildGlyphs = true;
  }
  DIALOGSTART("Font Glyphs")
  int w = main_window_xres*2/3;
  int h = main_window_yres*2/3;
  int glyphXRes = (w-16) / (countX > 0 ? countX : 1);
  int glyphYRes = glyphXRes;
  if (fontSource != NULL) {
    ImGui::BeginChild("DIALOGFONTGLYPHSCHILD",ImVec2((float)w,(float)h));
    double aspect = 1.0 / aspectRatio * main_window_xres / main_window_yres; if (aspect == 0) aspect = 1;
    ImVec2 c = ImGui::GetCursorScreenPos();
    ImGui::Image((ImTextureID)glyphTexture, ImVec2((float)glyphTextureWidth, (float)(glyphTextureHeight/aspect)));
    int count = 0;
    for (int k = 0; k < 0x10000; k++) {
      int k2 = k + unicodePlane * 0x10000;
      if (fontSource->hasGlyph(k2)) {
        int cx = count % countX;
        int cy = count / countX;
        int sx = cx * glyphXRes;
        int sy = (int)(((cy+1) * glyphYRes)/aspect-13);
        sx += (int)c.x; sy += (int)c.y;
        if (sx >= 0 && sy >= 0 && sx < (int)main_window_xres && sy < (int)main_window_yres) {
          ImGui::SetCursorScreenPos(ImVec2((float)sx,(float)sy));
          ImGui::TextColored(ImVec4(1,0,0,0.75),"^%04x",k);
        }
        count++;
      }
    }
    ImGui::EndChild();
  } else {
    ImGui::TextColored(ImVec4(1,0,0,1),"Couldn't find font");
  }
  if (rebuildGlyphs) {
    rebuildGlyphs = false;
    int glyphCount = 0;
    initStatusBar();
    for (int i = 0; i < 0x10000; i++) {if (fontSource->hasGlyph((unsigned short)i)) glyphCount++;}
    glyphTextureWidth = glyphXRes * countX;
    int countY = (glyphCount + countX - 1) / countX;
    glyphTextureHeight = glyphYRes * countY;
    Array<unsigned int> graphic; graphic.resize(glyphTextureWidth * glyphTextureHeight); unsigned int *dest = &graphic[0]; for (int j = 0; j < glyphTextureWidth*glyphTextureHeight; j++) {*dest++ = 0xffffffff;}
    int count = 0;
    for (int k = 0; k < 0x10000; k++) {
      if (k != 0 && (k % 0x1000)==0) updateStatusBar();
      int k2 = k + unicodePlane * 0x10000;
      if (fontSource->hasGlyph(k2)) {
        int cx = count % countX;
        int cy = count / countX;
        drawGlyph(fontSource,graphic,glyphTextureWidth,glyphTextureHeight,k2,cx*glyphXRes,cy*glyphYRes,glyphXRes,glyphYRes);
        count++;
      }
    }
    if (glyphTexture != 0) {glDeleteTextures(1,&glyphTexture); glyphTexture = 0;}
    glGenTextures(1,&glyphTexture);
    glBindTexture(GL_TEXTURE_2D,glyphTexture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA, glyphTextureWidth, glyphTextureHeight, 0, GL_RGBA, GL_BYTE, &graphic[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,0);
  }
  if (ImGui::Button("Close##DIALOGFONTGLYPHSCLOSE")) {
    if (fontSource != NULL) {delete fontSource; fontSource = NULL;}
    if (glyphTexture != 0) {glDeleteTextures(1,&glyphTexture); glyphTexture = 0;}
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogCopyPasteLoadedText(bool openIt) {
  static int loadedTextLength = 0;
  if (openIt) {
    loadedTextLength = loadedText.length()+1; // it's safe this way with our string class
  }
  DIALOGSTART("Copy paste text")
  ImGui::Text("Text from loaded file");
  ImVec2 boxSize((float)(main_window_xres*5/6),(float)(main_window_yres/3));
  DIALOGKEYSHERE();
  ImGui::InputTextMultiline("##DIALOGCOPYPASTELOADEDTEXTFROMFILE", &loadedText[0], loadedTextLength, boxSize); toolTip("The file you have loaded");
  ImGui::Text("Text to be pasted to");
  ImGui::InputTextMultiline("##DIALOGCOPYPASTELOADEDTEXTTOEDIT", textToSave, textToSaveLength, boxSize); toolTip("The text to be edited copy/paste etc..");
  if (ImGui::Button("Close##DIALOGCOPYPASTELOADEDTEXTCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogEditText(bool openIt) {
  DIALOGSTART("Edit text")
  ImVec2 boxSize((float)(main_window_xres*5/6),(float)(main_window_yres*2/3));
  DIALOGKEYSHERE();
  ImGui::InputTextMultiline("##DIALOGEDITTEXTTEXTTOEDIT", textToSave, textToSaveLength, boxSize); toolTip("The text to be edited");
  if (ImGui::Button("Close##DIALOGEDITTEXTCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogDisplacementMap(bool openIt) {

  static Layer *clone = NULL;
  static int layer = -1;
  static float displacementX = 1;
  static float displacementY = 1;
  static float scale = 10;
  static bool updateLayer = false;
  static int type = 1;
#define DISPLACEMENT_TYPE_COUNT 3
  static const char *displacementTypeNames[DISPLACEMENT_TYPE_COUNT] = {"Steepness","Grey(128) as base","Absolute"};

  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;

  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    layer = -1;
    updateLayer = true;
  }
  DIALOGSTART("Displacement mapping")
  ImGui::Text("The red channel is for x displacement");
  ImGui::Text("The green channel is for y displacement");
  ImGui::Text("");
  ImGui::Text("Select a layer as displacement source"); toolTip("This will be the graphical source for the displacement per pixel");
  ImGui::BeginChild("DIALOGDISPLACEMENTMAPCHILD", ImVec2((float)(main_window_xres/2),(float)(main_window_yres/3)));
  for (int i = 0; i < (int)currentCanvas->layers.size(); i++) {
    if (currentCanvas->layers[i] != l) {
      String buttonName = (layer == i ? ">" : " ") + String("Layer") + String::fromInt(i) + ":\"" + currentCanvas->layers[i]->name + "\"##" + String::fromInt(i);
      if (ImGui::Button(buttonName.c_str())) {
        updateLayer = true;
        layer = i;
      }
    }
  }
  ImGui::EndChild();

  if ((unsigned int)layer < (unsigned int)currentCanvas->layers.size()) {
    ImGui::Text("Type");ImGui::SameLine();if(ImGui::Combo("##DIALOGDISPLACEMENTMAPTYPE",&type, displacementTypeNames, DISPLACEMENT_TYPE_COUNT)) {updateLayer = true;} else toolTip("The type of pixel art scaling to apply");
    ImGui::Text("Displacment Scale"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGDISPLACEMENTMAPSCALE",&scale)) {updateLayer = true;} else toolTip("The magnitude of the pixel movement");
    ImGui::Text("Displacement in X"); ImGui::SameLine(); if (ImGui::SliderFloat("##DIALOGDISPLACEMENTMAPSLIDERX",&displacementX,-1,1)) {updateLayer = true;} else toolTip("How much the pixels should be moved in x*scale by the displacement map");
    ImGui::Text("Displacement in Y"); ImGui::SameLine(); if (ImGui::SliderFloat("##DIALOGDISPLACEMENTMAPSLIDERY",&displacementY,-1,1)) {updateLayer = true;} else toolTip("How much the pixels should be moved in y*scale by the displacement map");
  }

  if (updateLayer) {
    if (!ImGui::IsAnyItemActive()) {
      updateLayer = false;
      if ((unsigned int)layer < (unsigned int)currentCanvas->layers.size()) {
        if (!locked(l,LOCK_ANY)) {
          beforePaintOnAlpha(l);
          filterDisplacementMap(l->pixels, clone->pixels, l->width, l->height, displacementX*scale, displacementY*scale, type, l->pixelStates, l->hasSelection(), currentCanvas->layers[layer]);
          afterPaintOnAlpha(l);
          repaintLayer(l,true);
        }
      }
    }
  }

  if (ImGui::Button("Apply##DIALOGDISPLCEMEMNTMAPAPPLY")) {
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  } else toolTip("Do the displacement mapping");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGDISPLCEMEMNTMAPCLOSE")) {
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogResizeLayerByRepetition(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  if (l == NULL) return;
  static int newWidth = 1;
  static int newHeight = 1;
  if (openIt) {
    beforeUndoPoint();
    newWidth = l->width;
    newHeight = l->height;
  }
  DIALOGSTART("Resize layer by repetition")

  ImGui::PushItemWidth(7*14);
  ImGui::Text("New width"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGRESIZELAYERBYREPETITIONWIDTH",&newWidth,0,0)) {;} else toolTip("The new layer width");
  ImGui::Text("New height"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGRESIZELAYERBYREPETITIONHEIGHT",&newHeight,0,0)) {;} else toolTip("The new layer height");
  ImGui::PopItemWidth();
  if (newWidth < 1) newWidth = 1;
  if (newHeight < 1) newHeight = 1;

  if (ImGui::Button("Apply##DIALOGRESIZELAYERBYREPETITIONAPPLY")) {
    ImGui::CloseCurrentPopup();
    l->resizeLayerContentByRepetition(newWidth, newHeight);
    afterUndoPoint();
    repaintLayer(l, true);
  } else toolTip("Update width/height of this layer by repetition of its contents");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGRESIZELAYERBYREPETITIONCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");

  DIALOGEND()
}

void cropTwo(Layer *base, Layer *cropToo) {
  if (locked(base,LOCK_ANY)) return;
  if (locked(cropToo,LOCK_ANY)) return;
  if (base->width != cropToo->width || base->height != cropToo->height) return;
  float alphaThreshold = 0.5;
  bool first = true;
  int minX = 0, minY = 0, maxX = 0, maxY = 0;
  for (int y = 0; y < base->height; y++) {
    for (int x = 0; x < base->width; x++) {
      int a = base->pixels[x+y*base->width]>>24;
      if (a >= alphaThreshold) {
        if (first || x < minX) minX = x;
        if (first || y < minY) minY = y;
        if (first || x > maxX) maxX = x;
        if (first || y > maxY) maxY = y;
        first = false;
      }
    }
  }
  maxX++;
  maxY++;
  int w = base->width; int h = base->height;
  base->enlargenLayerBy(-minX,-minY,-(w-maxX),-(h-maxY));
  cropToo->enlargenLayerBy(-minX,-minY,-(w-maxX),-(h-maxY));
  shouldUpdateAll = true;
}

void dialogTurnToOutline(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float outlineSize = 1;
  static Layer *clone = NULL;
  static Layer *restoreClone = NULL;
  static bool updateLayer = false;
  static bool antialiasing = true;
  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    if (restoreClone != NULL) {delete restoreClone; restoreClone = NULL;}
    clone = l->clone();
    restoreClone = l->clone();
    updateLayer = true;
  }
  DIALOGSTART("Turn to outline")
  ImGui::PushItemWidth(7*14);
  ImGui::Text("Outline size (pixels)"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGTURNTOOUTLINESIZE", &outlineSize,0,64)) {;} else toolTip("How many pixels the outline should span"); 
  ImGui::SameLine(); if (roundButton("Preview##DIALOGTURNTOOUTLINEPREVIEW",true)) updateLayer = true;
  ImGui::Text("Antialiasing"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGTURNTOOUTLINEANTIALIASING", &antialiasing)) {updateLayer = true;}
  ImGui::PopItemWidth();
  if (outlineSize < 0) outlineSize = 0;
  if (outlineSize > 64) outlineSize = 64;

  bool apply = false; if (ImGui::Button("Apply##DIALOGTURNTOOUTLINEAPPLY")) {updateLayer = true; apply = true;}

  if (updateLayer) {
    updateLayer = false;
    if (l->width == clone->width && l->height == clone->height && (!locked(l,LOCK_ANY))) {
      int e = (int)(outlineSize + 1);
      l->enlargenLayerBy(e, e, e, e);
      clone->enlargenLayerBy(e, e, e, e);
      filterOutline(&l->pixels[0],&clone->pixels[0], l->width, l->height, outlineSize, antialiasing);
      if (escapeWasPressed) {apply = false; escapeWasPressed = false;}
      cropTwo(l, clone);
      repaintLayer(l,true);
    }
  }

  if (apply) {
    if (clone != NULL) {delete clone; clone = NULL;}
    if (restoreClone != NULL) {delete restoreClone; restoreClone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  } else toolTip("Use this outline");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGTURNTOOUTLINECLOSE")) {
    if (!locked(l,LOCK_ANY)) {l->getContentFromOtherLayer(restoreClone); l->transform = restoreClone->transform;}
    if (clone != NULL) {delete clone; clone = NULL;}
    if (restoreClone != NULL) {delete restoreClone; restoreClone = NULL;}
    shouldUpdateAll = true;
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogHalftone(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  const int halfToneTypeCount = 5;
  static const char *halfToneTypeNames[halfToneTypeCount] = {"Black/White","CMYK","RGB","RYB","RGB stylish"};
  static int type = 1;
  static float dotScale = 1.f;
  static float cellSize = 8;
  if (openIt) {
  }
  DIALOGSTART("Halftone")
  ImGui::PushItemWidth(7*14);
  ImGui::Text("Cell size (pixels)"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGHALFTONECELLSIZE", &cellSize)) {;} else toolTip("How many pixels one cell (width/height) of the halftone image should be"); 
  if (cellSize < 1) cellSize = 1;
  ImGui::PopItemWidth();
  ImGui::Text("Type"); ImGui::SameLine(); if (ImGui::Combo("##DIALOGHALFTONETYPE",&type,halfToneTypeNames,halfToneTypeCount)) {;} toolTip("In which color mixing mode the halftone should be created");
  ImGui::Text("Dot scale"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHALFTONEDOTSCALE", &dotScale); if (dotScale < 0) dotScale = 0; toolTip("The lesser the scale the less intense is the picture 1 = default");
  if (ImGui::Button("Apply##DIALOGHALFTONEAPPLY")) {
    filterHalftone(l, cellSize, type, dotScale);
    ImGui::CloseCurrentPopup();
  } else toolTip("Use this halftone setting");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGHALFTONECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogSprinkled(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float dotMinScale = 4.f;
  static float dotMaxScale = 8.f;
  static int sprinkleCount = 2000;
  static bool useCount = false;
  if (openIt) {
  }
  DIALOGSTART("Sprinkled")
  ImGui::TextColored(ImVec4(1,0,0,1),"This filter is currently mega slow with really big pictures");
  ImGui::PushItemWidth(7*14);
  ImGui::Text("Min sprinkle radius (pixels)"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGSPRINKLEDMINRADIUS", &dotMinScale)) {;} else toolTip("Smallest sprinkle size(radius)"); 
  ImGui::Text("Max sprinkle radius (pixels)"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGSPRINKLEDMAXRADIUS", &dotMaxScale)) {;} else toolTip("Biggest sprinkle size(radius)"); 
  ImGui::Text("With count"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGSSPRINKLECOUNTON",&useCount)) {;} else toolTip("Do you want a specific count of sprinkles");
  if (useCount!=0) {
    ImGui::Text("Sprinkle count"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGSPRINKLECOUNT", &sprinkleCount,0,0)) {;} else toolTip("How many sprinkles to paint maximal"); 
  }
  if (dotMinScale > dotMaxScale) dotMinScale = dotMaxScale;
  if (dotMaxScale < dotMinScale) dotMaxScale = dotMinScale;
  // currently this algorithm is too slow on big pictures e.g. full HD so we reduce it's performance impact with a minimum size of 4 here
  if (dotMinScale < 4) dotMinScale = 4;
  if (dotMaxScale < 4) dotMaxScale = 4;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGSPRINKLEDAPPLY")) {
    filterSprinkled(l, dotMinScale, dotMaxScale, useCount ? sprinkleCount : 0);
    ImGui::CloseCurrentPopup();
  } else toolTip("Use this sprinkled setting");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGSPRINKLEDCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogSprinkleBlackWhite(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float dotMinScale = 4.f;
  static float dotMaxScale = 8.f;
  static float dotScale = 1.f;
  static bool blackWhite = false;
  static bool normalizeColors = true;
  if (openIt) {
  }
  DIALOGSTART("Pointilyze")
  ImGui::TextColored(ImVec4(1,0,0,1),"This filter is currently mega slow with really big pictures");
  ImGui::PushItemWidth(7*14);
  ImGui::Text("Min sprinkle radius (pixels)"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGSPRINKLEBLACKWHITEMINRADIUS", &dotMinScale)) {;} else toolTip("Smallest sprinkle size(radius)"); 
  ImGui::Text("Max sprinkle radius (pixels)"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGSPRINKLEBLACKWHITEMAXRADIUS", &dotMaxScale)) {;} else toolTip("Biggest sprinkle size(radius)"); 
  ImGui::Text("Dot size increase factor"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGSPRINKLEBLACKWHITESIZEINC", &dotScale)) {;} else toolTip("How much the resulting circles should be made bigger"); 
  ImGui::Text("Black & white"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGSSPRINKLEBLACKWHITECOLORED",&blackWhite)) {;} else toolTip("Do you black & white or colors");
  if (!blackWhite) {
    ImGui::Text("Normalize colors"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGSSPRINKLEBLACKWHITENORMCOL",&normalizeColors)) {;} else toolTip("Should the colors keep their shininess");
  }
  if (dotScale > 2.f) dotScale = 2.f;
  if (dotScale < 0.01f) dotScale = 0.01f;
  if (dotMinScale > dotMaxScale) dotMinScale = dotMaxScale;
  if (dotMaxScale < dotMinScale) dotMaxScale = dotMinScale;
  // currently this algorithm is too slow on big pictures e.g. full HD so we reduce it's performance impact with a minimum size of 4 here
  if (dotMinScale < 4) dotMinScale = 4;
  if (dotMaxScale < 4) dotMaxScale = 4;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGSPRINKLEBLACKWHITEAPPLY")) {
    filterSprinkleBlackWhite(l, dotMinScale, dotMaxScale, !blackWhite, dotScale, normalizeColors);
    ImGui::CloseCurrentPopup();
  } else toolTip("Use this sprinkle black & white setting");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGSPRINKLEBLACKWHITECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogComic(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float steps = 8;
  static bool saturation = true;
  if (openIt) {
  }
  DIALOGSTART("Comic shader")
  ImGui::PushItemWidth(7*14);
  ImGui::Text("Brightness steps"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOMICSTEPS", &steps)) {;} else toolTip("How many lighting nuances the shader should have."); 
  if (steps<1) steps = 1;
  ImGui::PopItemWidth();
  ImGui::Text("Increase saturation"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGCOMICSAT",&saturation)) {;} else toolTip("Make comic shader output more colorful");
  if (ImGui::Button("Apply##DIALOGCOMICAPPLY")) {
    filterComic(l, steps, saturation);
    ImGui::CloseCurrentPopup();
  } else toolTip("Use this comic shader setting");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGCOMICCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogMedianize(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float cellSize = 8;
  if (openIt) {
  }
  DIALOGSTART("Medianize")
  ImGui::PushItemWidth(7*14);
  ImGui::Text("Cell size (pixels)"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGMEDIANIZECELLSIZE", &cellSize)) {;} else toolTip("How many pixels one cell (width/height) of a median center should be"); 
  if (cellSize < 1) cellSize = 1;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGMEDIANIZEAPPLY")) {
    filterMedianize(l, cellSize);
    ImGui::CloseCurrentPopup();
  } else toolTip("Use this medianize setting");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGMEDIANIZECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogSegmentation(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static int cellCountX = 16;
  static int cellCountY = 16;
  if (openIt) {
  }
  DIALOGSTART("Segmentation")
  ImGui::PushItemWidth(7*12);
  ImGui::Text("Watershed algorithm");
  ImGui::Text("Cell count in X"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGSEGMENTATIONCELLCOUNTX", &cellCountX)) {;} else toolTip("How many segmentation cells should be created over the whole width"); 
  ImGui::Text("Cell count in Y"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGSEGMENTATIONCELLCOUNTY", &cellCountY)) {;} else toolTip("How many segmentation cells should be created over the whole height"); 
  if (cellCountX < 1) cellCountX = 1;
  if (cellCountY < 1) cellCountY = 1;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGSEGMENTATIONAPPLY")) {
    filterSegmentation(l, cellCountX, cellCountY);
    ImGui::CloseCurrentPopup();
  } else toolTip("Start with the segmentation");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGSEGMENTATIONCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogFileInfo(bool openIt) {
  if (openIt) {
  }
  DIALOGSTART("File information##FILEINFORMATIONDIALOG2")
  ImGui::Text("Name:%s",currentFileInfo.fileName.last(40).c_str());
  ImGui::Text("Ext:%s",currentFileInfo.fileExtension.last(40).c_str());
  ImGui::Text("Path:%s",currentFileInfo.filePath.last(40).c_str());
  ImGui::Separator();
  ImGui::Text("Date:%s",currentFileInfo.fileModificationDate.last(40).c_str());
  ImGui::Text("Checksum:%s",currentFileInfo.md5Checksum.c_str());
  ImGui::Text("Load successful:%s", (!currentFileInfo.loadError) ? "yes":"no");
  ImGui::Separator();
  ImGui::Text("Is an image:%s", currentFileInfo.isImage ? "yes":"no");
  ImGui::Text("Width:%d", currentFileInfo.imageWidth);
  ImGui::Text("Height:%d", currentFileInfo.imageHeight);
  ImGui::Text("Palette size:%d", currentFileInfo.paletteSize);
  if (ImGui::Button("Close##DIALOGFILEINFOCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogFindFile(bool openIt, const char *shortPath2, const char *longFileName2) {
  static String folder, fileName;
  static Array<String> folders;
  static Array<String> found;
  if (openIt) {
    folder = shortPath2 != NULL ? String(shortPath2) : "";
    fileName = longFileName2 != NULL ? String(longFileName2) : "";
    folders.clear();
    folders.push_back(folder);
    found.clear();
  }
  DIALOGSTART("Find file##FINDFILEDIALOG2")

  String currentFolder = "";
  if (!folders.empty()) {
    String f = folders.back(); folders.pop_back();
    currentFolder = f;
    Array<File> current = dosGetFiles(shortFileName(f));
    if (f.startsWith(folder)) f = f.substr(folder.length());

    for (int i = 0; i < (int)current.size(); i++) {
      if (current[i].name.name == "." || current[i].name.name == "..") continue;
      String fileName2 = longFileName(current[i].name.full);
      if (current[i].attributes & DOS_ATTR_SUBDIR) {
        folders.insert(fileName2+"\\",0);
      } else {
        String fn = getName(fileName2)+getExtension(fileName2);
        if (toLower(fn).find(toLower(fileName))>=0) found.push_back(fileName2);
      }
    }
  }

  ImGui::Text("Looking for a file with this in it's name:\"%s\"", fileName.last(80).c_str());
  ImGui::Text("Base folder:\"%s\"",folder.last(80).c_str());
  if (!currentFolder.empty()) ImGui::TextColored(ImVec4(1,0,0,1),"Processing folder:\"%s\"", currentFolder.last(80).c_str());
  ImGui::Separator();
  ImGui::BeginChild("DIALOGFINDFILECHILD",ImVec2((float)main_window_xres * 3/4, (float)main_window_yres*3/4));
  for (int i = 0; i < (int)found.size(); i++) {
    ImGui::TextWrapped("%s",found[i].c_str());
  }
  ImGui::EndChild();
  ImGui::Separator();
  if (ImGui::Button("Close##DIALOGFINDFILECLOSE")) {
    folders.clear();
    found.clear();
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogBlackAndWhiteCurves(bool openIt) {
  static Layer *clone = NULL;
  static float gaussX = 2;
  static float  gaussY = 2;
  static float antialias = 1.f;
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static bool updatedValues = false;

  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    updatedValues = true;
  }
  DIALOGSTART("Black and white curvyness");

  ImGui::PushItemWidth(64);
  bool test = roundButton("Preview##DIALOGBLURTEST",true);
  ImGui::Text("Radius X"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGBLACKANDWHITECURVYNESSGAUSSX",&gaussX,0,0,2)) {updatedValues = true;} else toolTip("The width of the gaussian blur cell"); if (gaussX<0) gaussX = 0; if (gaussX>16384) gaussX = 16384;
  ImGui::Text("Radius Y"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGBLACKANDWHITECURVYNESSGAUSSY",&gaussY,0,0,2)) {updatedValues = true;} else toolTip("The height of the gaussian blur cell"); if (gaussY<0) gaussY = 0; if (gaussY>16384) gaussY = 16384;
  ImGui::Text("Antialias spread"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGBLACKANDWHITECURVYNESSANTIALIAS",&antialias,0,0,2)) {updatedValues = true;} else toolTip("How much the black white should be antialiased"); if (antialias<0) antialias = 0; if (antialias>255) antialias = 255;
  ImGui::PopItemWidth();

  bool apply = false;
  if (ImGui::Button("Apply##DIALOGBLACKANDWHITECURVYNESSAPPLY")) {
    apply = true;
  } else toolTip("Apply this curvyness to the layer");

  if (test||(apply && updatedValues)) {
    if (clone->width == l->width && clone->height == l->height && (!locked(l,LOCK_ANY))) {
      updatedValues = false;
      filterGaussBlur(l->pixels,clone->pixels, l->width, l->height, gaussX, gaussY,l->pixelStates,l->hasSelection());
      if (!escapeWasPressed) filterLuminanceBlackWhite(l, 128.f - antialias, 128.f + antialias);
      if (escapeWasPressed) {apply = false; escapeWasPressed = false;}
      repaintLayer(l,true);
    }
  }

  if (apply) {
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  }
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGBLACKANDWHITECURVYNESSCLOSE")) {
    if (!locked(l,LOCK_ANY)) {l->getContentFromOtherLayer(clone);l->transform = clone->transform;}
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Don't apply a curvyness here");
  DIALOGEND()
}

void dialogVoronoi(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static int pointCount = 10000;

  if (openIt) {
  }
  DIALOGSTART("Voronoi");

  ImGui::PushItemWidth(64);
  ImGui::Text("Point/cell count"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGVORONOIPOINTCOUNT",&pointCount,0,0)) {;} else toolTip("How many randomly positioned voronoi cells should be created"); if (pointCount<0) pointCount = 0; if (pointCount>100*100*100) pointCount = 100*100*100;
  ImGui::PopItemWidth();

  if (ImGui::Button("Apply##DIALOGVORONOIAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterVoronoi(l, pointCount);
  } else toolTip("Apply the Voronoi filter");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGVORONOICLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply a curvyness here");
  DIALOGEND()
}

void dialogHatcherize(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float lineWidth = 10.f;
  static float angleStart = 15.f;
  static float angleEnd = 15.f;
  static float hueSectors = 8.f;
  static float lumaSteps = 1024.f;
  static float intensity = 0.75f;
  static bool blackWhite = true;
  static bool crossed = false;
  static float crossAngle = 45.f;

  if (openIt) {
  }
  DIALOGSTART("Hatcherize");

  ImGui::PushItemWidth(64);
  ImGui::Text("Bar width"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHATCHERIZEWIDTH",&lineWidth); toolTip("How wide the hatching lines are in pixels"); if (lineWidth<0.f) lineWidth = 0.f;
  //ImGui::Text("Hue sector count (rotation)"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHATCHERIZESECTORS",&hueSectors); toolTip("How many different oriented hatchings"); if (hueSectors<1.f) hueSectors = 1.f;
  ImGui::Text("Angle"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHATCHERIZESTARTANGLE",&angleStart); toolTip("How the hatchings are rotated in the first sector");
  //ImGui::Text("Angle end (rotation)"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHATCHERIZEENDANGLE",&angleEnd); toolTip("How the hatchings are rotated in the last sector");
  angleEnd = angleStart;
  if (angleStart<0.f) angleStart = 0.f;
  if (angleStart>360.f) angleStart = 360.f;
  if (angleEnd<0.f) angleEnd = 0.f;
  if (angleEnd>360.f) angleEnd = 360.f;
  ImGui::Text("Intensity"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHATCHERIZEINTENSITY",&intensity); toolTip("how big should the hatchings be in respect to the section size");
  if (intensity < 0.f) intensity = 0.f;
  if (intensity > 100.f) intensity = 100.f;
  ImGui::Text("Black white"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGHATCHERIZEBLACKWHITE",&blackWhite)) {;} else toolTip("Should the colors of the layer be taken or just black and white");
  //ImGui::Text("Luma steps"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHATCHERIZELUMASTEPS",&lumaSteps); toolTip("How many different widths for the luminances"); if (lumaSteps<1.f) lumaSteps = 1.f;
  ImGui::Text("Crossed"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGHATCHERIZECROSSED",&crossed)) {;} else toolTip("Add a second layer of hatching with some angle difference");
  if (crossed) {
    ImGui::Text("Cross angle difference"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHATCHERIZECROSSANGLE",&crossAngle); toolTip("Second layer of hatchings angle difference");
  }

  ImGui::PopItemWidth();

  if (ImGui::Button("Apply##DIALOGHATCHERIZEAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterHatcherize(l, lineWidth, intensity, hueSectors, angleStart, angleEnd, lumaSteps, blackWhite, crossed, crossAngle);
  } else toolTip("Apply the Hatcherize/Hatching filter");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGHATCHERIZECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply a Hatchings here");
  DIALOGEND()
}

void dialogFisheye(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float perspective = 1;
  static float roundness = 4;
  if (openIt) {
  }
  DIALOGSTART("Fisheye");
  ImGui::PushItemWidth(64);
  ImGui::Text("Perspective"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGFISHEYEPERSPECTIVE",&perspective); toolTip("The distortion of the fisheye lens");
  ImGui::Text("Zoom"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGFISHEYEROUNDNESS",&roundness); toolTip("How bent the lens is");
  if (roundness < 0.001f) roundness = 0.001f;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGFISHEYEAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterFisheye(l,perspective, roundness);
  } else toolTip("Apply the Fisheye filter");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGFISHEYECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply a Fisheye here");
  DIALOGEND()
}

void dialogWaterdrop(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float freq = 5;
  static float disp = 10;
  static float wobble = 0.02;
  if (openIt) {
  }
  DIALOGSTART("Waterdrop");
  ImGui::PushItemWidth(64);
  ImGui::Text("Frequency"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGWATERDOPFREQUENCY",&freq); toolTip("How many waves are visible");
  ImGui::Text("Angular displacement"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGWATERDROPDISPLACEMENT",&disp); toolTip("How every wave is sheered");
  ImGui::Text("Wobble"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGWATERDROPWOBBE",&wobble); toolTip("How every wave is wobbling");
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGWATERDROPAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterWaterdrop(l,freq,disp,wobble);
  } else toolTip("Apply the Waterdrop filter");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGWATERDROPCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply a Waterdrop effect here");
  DIALOGEND()
}

void dialogTileDistortion(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float tileWidth = 32;
  static float tileHeight = 32;
  static float tileMoveX = 8;
  static float tileMoveY = 8;
  static bool loop = false;
  if (openIt) {
  }
  DIALOGSTART("Tiledistortion");
  ImGui::PushItemWidth(64);
  ImGui::Text("Tile width"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGTILEDISTORTIONW",&tileWidth); toolTip("How big one tile is in x");
  ImGui::Text("Tile height"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGTILEDISTORTIONH",&tileHeight); toolTip("How big one tile is in y");
  ImGui::Text("Tile move x"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGTILEDISTORTIONX",&tileMoveX); toolTip("How many pixels to move one tile in x");
  ImGui::Text("Tile move y"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGTILEDISTORTIONY",&tileMoveY); toolTip("How many pixels to move one tile in y");
  ImGui::Text("Random version"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGTILEDISTORTIONLOOP",&loop); toolTip("Should each tile be looping");
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGTILEDISTORTIONAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterTileDist(l,tileWidth,tileHeight,tileMoveX,tileMoveY,!loop);
  } else toolTip("Apply the Tile distortion filter");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGTILEDISTORTIONCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply the Tile distortion effect here");
  DIALOGEND()
}

void dialogDistortion(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float influence = 100;
  static int seed = 1111;
  if (openIt) {
  }
  DIALOGSTART("Distortion");
  ImGui::PushItemWidth(64);
  ImGui::Text("Influence"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGDISTORTIONINFLUENCE",&influence); toolTip("How much distortion to add");
  ImGui::Text("Random seed"); ImGui::SameLine(); ImGui::InputInt("##DIALOGDISTORTIONSEED",&seed,0,0); toolTip("Which random number to start with");
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGDISTORTIONAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterDist(l,influence,seed);
  } else toolTip("Apply the distortion filter");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGDISTORTIONCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply the distortion effect here");
  DIALOGEND()
}

void dialogFlatNoise(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float influence = 1.f;
  static bool circular = false;
  static float circularRadius = 10.f;
  if (openIt) {
  }
  DIALOGSTART("Flat noise");
  ImGui::PushItemWidth(64);
  ImGui::Text("Circular noise"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGFLATNOISECIRCULARON",&circular);
  if (!circular) {
    ImGui::Text("Influence"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGFLATNOISE",&influence); toolTip("How much distortion to add");
  } else {
    ImGui::Text("Radius"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGFLATNOISERADIUS",&circularRadius); toolTip("How many pixels around a pixel should be included");
  }
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGFLATNOISEAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterFlatNoise(l,influence,circular,circularRadius);
  } else toolTip("Apply the noise filter");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGFLATNOISECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply the noise effect here");
  DIALOGEND()
}

void dialogNonMaximumSupressionPoints(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float influence = 1.f;
  if (openIt) {
  }
  DIALOGSTART("Glitter");
  ImGui::PushItemWidth(64);
  ImGui::Text("Influence"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGGLITTERINTENSITY",&influence); toolTip("How much distortion to add");
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGINTERESSTINGPOINTSAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterNonMaximumSupressionPoints(l,influence);
  } else toolTip("Apply the points filter");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGINTERESSTINGPOINTSCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply the points effect here");
  DIALOGEND()
}

void dialogEditTextFile(bool openIt) {
  if (openIt) {
  }
  DIALOGSTART("Edit text file##EDITTEXTFILEIMPL")
  ImGui::Text("%s",editTextFileName.last(40).c_str());
  ImGui::Separator();
  if (!editText.empty()) {
    ImVec2 boxSize((float)(main_window_xres*5/6),(float)(main_window_yres*2/3));
    DIALOGKEYSHERE();
    ImGui::InputTextMultiline("##DIALOGEDITTEXTFILETEXTTOEDIT", &editText[0], editText.size(), boxSize); toolTip("The text to be edited");
    if (ImGui::Button("Save##DIALOGEDITTEXTFILESAVE")) {
      saveEditedText();
      ImGui::CloseCurrentPopup();
    } else toolTip("Saves the text and overwrites the old file");
    ImGui::SameLine();
  } else {
    ImGui::Text("Some problem with the text file / loading.");
  }
  if (ImGui::Button("Close##DIALOGEDITTEXTFILECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogSettings(bool openIt) {
  if (openIt) {
  }
  DIALOGSTART("Settings")
  bool regen = false;
  dialogLoadSaveOff = true; dialogLoadSave(false,DIALOG_NONE); if (shouldUpdateAll) regen = true;
  if (roundButton("Load##DIALOGSETTINGLOAD",true)) {dialogLoadSave(true,DIALOG_LOADSETTINGS);}
  ImGui::SameLine();
  if (roundButton("Save##DIALOGSETTINGSAVE",true)) dialogLoadSave(true,DIALOG_SAVESETTINGS);
  ImGui::SameLine();
  ImGui::Text("%s",settingsFileName.last(40).c_str());
  ImGui::Separator();
  ImGui::Text("Undo enabled"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSETTINGSUNDOENABLED",&useUndo);
  ImGui::Separator();
  ImGui::Text("Default author"); ImGui::SameLine(); ImGui::InputText("##DIALOGSETTINGAUTHOR",defaultCanvasAuthor,PICTURENAMEMAX);
  sprintf(tempCommentBuffer,"%s",defaultCanvasComment.c_str());
  ImGui::Text("Default comment"); ImGui::SameLine(); ImGui::InputTextMultiline("##DIALOGSETTINGCOMMENT",tempCommentBuffer,PICTURECOMMENTMAX);
  defaultCanvasComment = String(tempCommentBuffer);
  ImGui::Separator();
  ImGui::Text("Create new picture settings");
  ImGui::Separator();
  ImGui::PushItemWidth(10*7);
  float k;
  k = defaultCanvasPixelSizeX; ImGui::Text("  Pixel size x"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGSETTINGSPIXELSX",&k); if (k < 0.01f) k = 0.01f; defaultCanvasPixelSizeX = k;
  k = defaultCanvasPixelSizeY; ImGui::Text("  Pixel size y"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGSETTINGSPIXELSY",&k); if (k < 0.01f) k = 0.01f; defaultCanvasPixelSizeY = k;
  k = defaultCanvasRotation; ImGui::Text("  Canvas rotation"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGSETTINGSCROT",&k); if (k < 0) k = 0; if (k > 360) k = 360; defaultCanvasRotation = k;
  ImGui::Separator();
  ImGui::Text("  Grid on"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSETTINGSGRIDON",&defaultCanvasGridOn);
  ImGui::Text("  Grid step x"); ImGui::SameLine(); ImGui::InputInt("##DIALOGSETTINGSGRIDX",&defaultCanvasGridStepX); if (defaultCanvasGridStepX<1) defaultCanvasGridStepX = 1;
  ImGui::Text("  Grid step y"); ImGui::SameLine(); ImGui::InputInt("##DIALOGSETTINGSGRIDY",&defaultCanvasGridStepY); if (defaultCanvasGridStepY<1) defaultCanvasGridStepY = 1;
  ImGui::Text("  Grid offset x"); ImGui::SameLine(); ImGui::InputInt("##DIALOGSETTINGSGRIDOX",&defaultCanvasGridOffsetX);
  ImGui::Text("  Grid offset y"); ImGui::SameLine(); ImGui::InputInt("##DIALOGSETTINGSGRIDOY",&defaultCanvasGridOffsetY);
  ImGui::PopItemWidth();
  ImGui::Separator();
  ImGui::Text("Always with brush outline"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSETTING1",&outlineAlways);
  ImGui::Text("Show rulers"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSETTING2",&rulersOn);
  ImGui::Text("Show layer info"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSETTING3",&layerInfoOn);
  ImGui::Text("Transparency pattern fixed"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSETTING4",&transparencyFixed);
  ImGui::Text("Visible undo/redo"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSETTING5",&visibleUndo);
  ImGui::Text("Visible layer switch"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSETTING6",&visibleLayerSwitch);
  ImGui::Text("Animated fitting button"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGSETTING7",&showSomethingToFitAnim);
  ImGui::Separator();
  ImGui::Text("Vintage color wheel"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGSETTING8",&alternativeColorWheel)) regen = true;
  ImGui::Text("Show skin tone range in hue"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGSETTING9",&showSkinTone)) regen = true;
  ImGui::Separator();
  ImGui::Text("Luminance values"); 
  ImGui::PushItemWidth(10*7);
  ImGui::SameLine(); ImGui::InputFloat("##DIALOGSETTINGLUMAR",&luminanceValues[0]);
  ImGui::SameLine(); ImGui::InputFloat("##DIALOGSETTINGLUMAG",&luminanceValues[1]);
  ImGui::SameLine(); ImGui::InputFloat("##DIALOGSETTINGLUMAB",&luminanceValues[2]);
  ImGui::Text("Default 0.2126 0.7152 0.0722");
  ImGui::PopItemWidth();
  ImGui::Separator();

  if (regen) reGenColorWheel();

  if (ImGui::Button("Close##DIALOGSETTINGSCLOSE")) {
    ImGui::CloseCurrentPopup();
    reGenColorWheel();
    shouldUpdateAll = true;
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogTemperature(bool openIt) {
  static Layer *clone = NULL;
  static double initialKelvin = 0;
  static float newKelvin = 0;
  static bool update = false;
  Layer *l = currentCanvas->getActiveLayer();
  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    initialKelvin = getColorTemperature(l);
    newKelvin = initialKelvin;
    update = false;
  }
  DIALOGSTART("Color temperature [incomplete]")
  ImGui::PushItemWidth(7*10);
  ImGui::Text("Temperature"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGTEMPERATURENEWK",&newKelvin,0,0,2); if (newKelvin < 1500) newKelvin = 1500; if (newKelvin > 15000) newKelvin = 15000;
  ImGui::PopItemWidth();
  ImGui::SameLine(); if (roundButton("Preview##DIALOGTEMPERATUREPREVIEW",true)) update = true;
  bool apply = false; if (ImGui::Button("Apply##DIALOGTEMPERATUREAPPLY")) {update=true; apply=true;}
  if (update) {
    update = false;
    filterSetColorTemperature(l, clone, newKelvin - initialKelvin);
    newKelvin = (float)getColorTemperature(l);
    shouldUpdateAll = true;
  }
  if (apply) {
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  } else toolTip("Do the temperature change");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGTEMPERATURECLOSE")) {
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogPaletteTransfer(bool openIt) {
  static Layer *clone = NULL;
  static float intensity = 3;
  static bool update = false;
  static bool keepLuma = true;
  Layer *l = currentCanvas->getActiveLayer();
  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    update = false;
  }
  DIALOGSTART("Palette transfer")
  ImGui::PushItemWidth(7*10);
  ImGui::Text("Keep luminances"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGPALETTETRANSFERKEEPLUMA", &keepLuma);
  ImGui::Text("Intensity"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGPALETTETRANSFERINTENSITY",&intensity,0,0,2); if (intensity < 0.01f) intensity = 0.01f; if (intensity > 100.f) intensity = 100.f;
  ImGui::PopItemWidth();
  ImGui::SameLine(); if (roundButton("Preview##DIALOGPALETTETRANSFERPREVIEW",true)) update = true;
  bool apply = false; if (ImGui::Button("Apply##DIALOGPALETTETRANSFERAPPLY")) {update=true; apply=true;}
  if (update) {
    update = false;
    filterPaletteTransfer(l, clone, intensity, keepLuma);
    shouldUpdateAll = true;
  }
  if (apply) {
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  } else toolTip("Do the palette transfer");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGPALETTETRANSFERCLOSE")) {
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogHoughLines(bool openIt) {
  static float edgeThreshold = 32;
  static float lineThreshold = 0;
  if (openIt) {
  }
  DIALOGSTART("Hough lines")
  ImGui::PushItemWidth(7*10);
  ImGui::Text("Edge detection damping"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHOUGHLINESEDGET", &edgeThreshold); toolTip("Values(0..255) reduces edge detection sensitivity");
  ImGui::Text("Line cut"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGHOUGHLINESLINES", &lineThreshold); toolTip("Values(0..1) cuts out not so prominent lines");
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGHOUGHLINESAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterHoughLines(edgeThreshold, lineThreshold);
  } else toolTip("Apply the hough lines");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGHOUGHLINESCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Just close this view");
  DIALOGEND()
}

int unorderedLayerMode(int ordered) {
  const int itemCount = LAYERMODES_ORDERED_COUNT; static int ordering[itemCount] = {LAYERMODES_ORDERED}; return (unsigned int)ordered<(unsigned int)itemCount?ordering[ordered]:0;
}

void dialogLayerModes(bool openIt) {
  const int tilesPerRow = 5;
  static int tileWidth = 0;
  static int tileHeight = 0;
  static GLuint texture = 0;
  static int baseMode = 0;
  static int modeBefore = 0;
  static bool scrollReset = false;
  static bool rebuildTexture = false;
  static bool somethingChanged = false;
  static float opacity;
  static float opacityBefore;
  Layer *l = currentCanvas->getActiveLayer();
  if (openIt) {
    beforeUndoPoint();
    baseMode = l != NULL ? l->mode : 0; modeBefore = baseMode;
    opacity = l != NULL ? l->state.alpha : 1; opacityBefore = opacity;
    tileWidth = main_window_xres*3/4/tilesPerRow;
    double aspect = 1.0 / aspectRatio * main_window_xres / main_window_yres; if (aspect == 0) aspect = 1;
    tileHeight = tileWidth*aspect;
    if (texture != 0) {glDeleteTextures(1,&texture); texture = 0;}
    scrollReset = true;
    rebuildTexture = true;
    somethingChanged = false;
  }
  DIALOGSTART("Paint mode grid")
  static double k = 0; k += timeDelta*2; k = fmod(k,100); int t = (int)k;

  if (rebuildTexture) {
    rebuildTexture = false;

    double canvasWidth = currentCanvas->canvasX1-currentCanvas->canvasX0;
    double canvasHeight = currentCanvas->canvasY1-currentCanvas->canvasY0;
    if (canvasWidth < 1) canvasWidth = 1;
    if (canvasHeight < 1) canvasHeight = 1;
    double scale = (double)tileWidth/canvasWidth;
    double a2 = aspectRatio * main_window_yres / main_window_xres;
    if (canvasHeight * scale > tileHeight) scale = (double)tileHeight/canvasHeight/a2;
    double scaleX = scale;
    double scaleY = scale * a2;

    if (texture != 0) {glDeleteTextures(1,&texture); texture = 0;}
    int count = LAYERMODES_ORDERED_COUNT;
    Array<unsigned int> pixels; pixels.resize(tileWidth*tileHeight*count);
    float opacityBefore = l != NULL ? l->state.alpha:1;
    for (int i = 0; i < count; i++) {
      if (l != NULL) {
        l->mode = unorderedLayerMode(i);
        l->state.alpha = opacity;
      }
      Canvas *copyCanvas = new Canvas();
      copyCanvas->init(tileWidth,tileHeight);
      copyCanvas->canvasX0 = 0; copyCanvas->canvasY0 = 0;
      copyCanvas->canvasX1 = tileWidth; copyCanvas->canvasY1 = tileHeight;
      copyCanvas->transform.fresh();
      copyCanvas->transform.scaleAround(1.0/scaleX,1.0/scaleY,0,0);
      copyCanvas->transform.translate(currentCanvas->canvasX0*scaleX,currentCanvas->canvasY0*scaleY);
      double moveX = (canvasWidth-(double)tileWidth/scaleX)*0.5;
      double moveY = (canvasHeight-(double)tileHeight/scaleY)*0.5;
      copyCanvas->transform.translate(moveX*scaleX, moveY*scaleY);
      copyCanvas->layers = currentCanvas->layers; copyCanvas->update(true); copyCanvas->layers.clear();
      Layer *l2 = layerFromCanvas(copyCanvas);
      for (int y = 0; y < tileHeight; y++) {
        for (int x = 0; x < tileWidth; x++) {
          pixels[x+(y+i*tileHeight)*tileWidth] = l2->pixels[x+y*l2->width];
        }
      }
      delete l2; delete copyCanvas;
    }
    if (l != NULL) {
      l->mode = baseMode;
      l->state.alpha = opacityBefore;
    }
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA, tileWidth, tileHeight*count, 0, GL_RGBA, GL_BYTE, &pixels[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,0);
  }

  if (l != NULL) {
    ImGui::Text("\"%s\"",l->name); 
    ImGui::SameLine();
    float opacity2 = opacity * 100.f; ImGui::Text("Opacity"); ImGui::SameLine(); if (ImGui::SliderFloat("##DIALOGLAYERMODESS",&opacity2,0,100.f,"%.2f%%")) {somethingChanged = true;} 
    opacity = opacity2 / 100.f;
    if (!ImGui::IsAnyItemActive() && somethingChanged) {somethingChanged = false; rebuildTexture = true; shouldUpdateAll = true; if (l != NULL) {l->state.alpha = opacity;}}
    if (opacity < 0) opacity = 0; 
    if (opacity > 1) opacity = 1;
    ImGui::SameLine();
    ImGui::Text("mode:%s[%s]",layerModeNames[baseMode],layerModeNamesFull[baseMode]);
  }

  ImGui::BeginChild("##LAYERMODESCHILD",ImVec2((tileWidth+4)*tilesPerRow+16,main_window_yres*3/4));
  if (scrollReset) {scrollReset = false; ImGui::SetScrollHere();}
  ImGui::Text("");
  int count = LAYERMODES_ORDERED_COUNT;
  if (texture != 0) {
    for (int i = 0; i < count; i++) {
      int mode = unorderedLayerMode(i);
      bool isCurrent = mode == baseMode;
      if ((int)(i % tilesPerRow)!=0) ImGui::SameLine();
      ImGui::Image((ImTextureID)texture, ImVec2(tileWidth,tileHeight), ImVec2(0,(float)i/count), ImVec2(1,(float)(i+1)/count));
      if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(0)) {
        baseMode = unorderedLayerMode(i);
        if (l != NULL) {l->mode = baseMode; shouldUpdateAll = true;}
      }
      ImVec2 minB = ImGui::GetItemRectMin(); ImVec2 maxB = ImGui::GetItemRectMax();
      ImGui::GetWindowDrawList()->AddRect(minB,maxB,isCurrent ? ((t & 1) ? 0xff0000ff:0xff000000) : 0xff000000);
      toolTip("mode:%s[%s]",layerModeNames[mode],layerModeNamesFull[mode]);
      float f = (float)ImGui::GetWindowFontSize();
      ImVec2 p = ImVec2(minB.x,maxB.y-f); p.x += 2; p.y -= 1;
      ImVec2 pn = p; pn.y += 1;
      ImGui::GetWindowDrawList()->AddText(ImGui::GetWindowFont(),f,pn,0xff000000, layerModeNames[mode]);
      ImGui::GetWindowDrawList()->AddText(ImGui::GetWindowFont(),f,p,0xff808000, layerModeNames[mode]);
    }
  }
  ImGui::EndChild();

  if (ImGui::Button("Apply##DIALOGLAYERMODESAPPLY")) {
    ImGui::CloseCurrentPopup();
    if (texture != 0) {glDeleteTextures(1,&texture); texture = 0;}
    if (l != NULL) {
      l->mode = baseMode;
      l->state.alpha = opacity;
    }
    afterUndoPoint();
    shouldUpdateAll = true;
  } else toolTip("Use the selected layer mode");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGLAYERMODESCLOSE")) {
    ImGui::CloseCurrentPopup();
    if (texture != 0) {glDeleteTextures(1,&texture); texture = 0;}
    if (l != NULL) {
      l->mode = modeBefore;
      l->state.alpha = opacityBefore;
    }
    shouldUpdateAll = true;
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogQuadtree(bool openIt) {
  static float maxLumaDistance = 0.1f;
  static bool spheres = true;
  static bool invSpheres = false;
  if (openIt) {
  }
  DIALOGSTART("Quadtree")
  ImGui::PushItemWidth(7*10);
  ImGui::Text("Max luminance distance per cell"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGQUADTREEL",&maxLumaDistance); toolTip("The bigger the bigger the cells");
  ImGui::Text("Paint spheres"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGQUADTREES",&spheres); toolTip("Fills the quadtree cells with circles");
  if (spheres) {
    ImGui::SameLine();
    ImGui::Text("Inverted"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGQUADTREEIS",&invSpheres); toolTip("If selected the circles are light instead of dark");
  }
  if (maxLumaDistance < 0) maxLumaDistance = 0;
  if (maxLumaDistance > 1) maxLumaDistance = 1;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGQUADTREEAPPLY")) {
    ImGui::CloseCurrentPopup();
    filterQuadtree(maxLumaDistance, spheres, invSpheres);
    shouldUpdateAll = true;
  } else toolTip("Do the quadtree effect");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGQUADTREECLOSE")) {
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogZoomLayers(bool openIt) {
  static float zoomByX = 2.f;
  static float zoomByY = 2.f;
  static float divisorX = 1.f;
  static float divisorY = 1.f;
  static bool inverse = false;
  static double w = 0, h = 0;
  if (openIt) {
    w = 0; h = 0;
    Layer *layer = NULL; int count = 0;
    for (int i = 0; i < (int)currentCanvas->layers.size(); i++) {
      Layer *l = currentCanvas->layers[i]; if (l->state.active || l->state.selected) { layer = l; count++; }
    }
    if (count == 1) layer->getZoomedSize(w,h);
  }
  DIALOGSTART("Zoom layer(s) by")
  if (w != 0 && h != 0) {
    ImGui::Text("Layer width[%0.2f] height[%0.2f]", (float)w, (float)h);
    ImGui::Separator();
  }
  ImGui::PushItemWidth(7*10);
  ImGui::Text("X Zoom factor"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGZOOMLAYERSFX",&zoomByX); toolTip("The layer(s) get stretched in x by this factor");
  ImGui::SameLine();
  ImGui::Text("X Divisor"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGZOOMLAYERSDX",&divisorX); toolTip("The zoom factor gets divided by this first (for e.g. new width calculations) (default:1.0)");
  ImGui::Text("Y Zoom factor"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGZOOMLAYERSFY",&zoomByY); toolTip("The layer(s) get stretched in y by this factor");
  ImGui::SameLine();
  ImGui::Text("Y Divisor"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGZOOMLAYERSDY",&divisorY); toolTip("The zoom factor gets divided by this first (for e.g. new width calculations) (default:1.0)");
  ImGui::Text("Inverse"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGZOOMLAYERSI",&inverse); toolTip("Uses 1/zoom instead of pure zoom");
  if (zoomByX < 0.001f) zoomByX = 0.001f;
  if (zoomByY < 0.001f) zoomByY = 0.001f;
  if (divisorX < 0.0001f) divisorX = 0.0001f;
  if (divisorY < 0.0001f) divisorY = 0.0001f;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGZOOMLAYERSAPPLY")) {
    ImGui::CloseCurrentPopup();
    beforeUndoPoint();
    double kx = (double)zoomByX; double ky = (double)zoomByY;
    if (divisorX != 0) kx /= divisorX;
    if (divisorY != 0) ky /= divisorY;
    if (inverse && kx != 0) kx = 1.0/kx;
    if (inverse && ky != 0) ky = 1.0/ky;
    currentCanvas->zoomLayersBy(kx,ky);
    flashCurrentLayers();
    afterUndoPoint();
    shouldUpdateAll = true;
  } else toolTip("Apply the stretch");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGZOOMLAYERSCLOSE")) {
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Just close this view");
  DIALOGEND()
}

void dialogSetColorComponents(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float hue=0, saturation=0, lightness=0;
  static bool hueOn = false, saturationOn = false, lightnessOn = false;
  static float red = 0, green = 0, blue = 0;
  static bool rOn = false, gOn = false, bOn = false;
  if (openIt) {
  }
  DIALOGSTART("Set color components");

  ImGui::PushItemWidth(362);
  float *v = NULL;

  if (ImGui::Checkbox("##DIALOGSETCOLORCOMPONENTSHUEON",&hueOn)) {if (hueOn) {rOn=gOn=bOn=false;}} else toolTip("Should change the hue of the pixels"); 
  ImGui::SameLine(); ImGui::Text("Hue       "); ImGui::SameLine();
  blitColorSliderBackground(ImGui::GetCursorScreenPos(),3,362);
  ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(0,0,0,0));
  v = &hue; if (ImGui::SliderFloat("##DIALOGSETCOLORCOMPONENTSHUE",v,0,360)) {if (*v<0) *v = 0; if (*v>360) {*v = 360;} hueOn = true; rOn=gOn=bOn=false;} else toolTip("Change the hue of the selection");
  ImGui::PopStyleColor();
  if (ImGui::Checkbox("##DIALOGSETCOLORCOMPONENTSSATON",&saturationOn)) {if (saturationOn) {rOn=gOn=bOn=false;}} else toolTip("Should change the saturation of the pixels"); 
  ImGui::SameLine(); ImGui::Text("Saturation"); ImGui::SameLine();
  v = &saturation; if (ImGui::SliderFloat("##DIALOGSETCOLORCOMPONENTSSATURATION",v,0,2)) {if (*v<0) *v = 0; if (*v>2) {*v = 2;} saturationOn = true; rOn=gOn=bOn=false;} else toolTip("Change the saturation of the selection");
  if (ImGui::Checkbox("##DIALOGSETCOLORCOMPONENTSLIGHTNESSON",&lightnessOn)) {if (lightnessOn) {rOn=gOn=bOn=false;}} else toolTip("Should change the lightness of the pixels"); 
  ImGui::SameLine(); ImGui::Text("Lightness "); ImGui::SameLine();
  v = &lightness; if (ImGui::SliderFloat("##DIALOGSETCOLORCOMPONENTSLIGHTNESS",v,0,1)) {if (*v<0) *v = 0; if (*v>4) {*v = 4;} lightnessOn = true; rOn=gOn=bOn=false;} else toolTip("Change the lightness of the selection");

  if (ImGui::Checkbox("##DIALOGSETCOLORCOMPONENTSRON",&rOn)) {if (rOn) {hueOn = saturationOn = lightnessOn = false;}} else toolTip("Should change the red value of the pixels"); 
  ImGui::SameLine(); ImGui::Text("Red       "); ImGui::SameLine();
  v = &red; if (ImGui::SliderFloat("##DIALOGSETCOLORCOMPONENTSRED",v,0,255)) {if (*v<0) *v = 0; if (*v>255) {*v = 255;} rOn = true; hueOn = saturationOn = lightnessOn = false;} else toolTip("Change the red value of the selection");
  if (ImGui::Checkbox("##DIALOGSETCOLORCOMPONENTSGON",&gOn)) {if (gOn) {hueOn = saturationOn = lightnessOn = false;}} else toolTip("Should change the green value of the pixels"); 
  ImGui::SameLine(); ImGui::Text("Green     "); ImGui::SameLine();
  v = &green; if (ImGui::SliderFloat("##DIALOGSETCOLORCOMPONENTSGREEN",v,0,255)) {if (*v<0) *v = 0; if (*v>255) {*v = 255;} gOn = true; hueOn = saturationOn = lightnessOn = false;} else toolTip("Change the green value of the selection");
  if (ImGui::Checkbox("##DIALOGSETCOLORCOMPONENTSBON",&bOn)) {if (bOn) {hueOn = saturationOn = lightnessOn = false;}} else toolTip("Should change the blue value of the pixels"); 
  ImGui::SameLine(); ImGui::Text("Blue      "); ImGui::SameLine();
  v = &blue; if (ImGui::SliderFloat("##DIALOGSETCOLORCOMPONENTSBLUE",v,0,255)) {if (*v<0) *v = 0; if (*v>255) {*v = 255;} bOn = true; hueOn = saturationOn = lightnessOn = false;} else toolTip("Change the blue value of the selection");

  ImGui::PopItemWidth();

  if (ImGui::Button("Apply##DIALOGSETCOLORCOMPONENTSAPPLY")) {
    ImGui::CloseCurrentPopup();
    beforeUndoPoint();
    if (hue || saturation || lightness) filterSetComponentsHSL(l, hueOn, saturationOn, lightnessOn, hue, saturation, lightness);
    if (rOn || gOn || bOn) filterSetComponentsRGB(l, rOn, gOn, bOn, red, green, blue);
    afterUndoPoint();
    updatedPixels(l);
    repaintLayer(l,true);
  } else toolTip("Apply these color changes");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGSETCOLORCOMPONENTSCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply a color component change here");
  DIALOGEND()
}

#define HOTKEY(__char__,__ctrl__,__alt__,__text__) ImGui::Text("%s",__text__);

void dialogHotkeys(bool openIt) {
  DIALOGSTART("Hotkeys")
  ImGui::BeginChild("DIALOGHOTKEYSCHILD", ImVec2(main_window_xres*3/4,main_window_yres*3/4));
  HOTKEY_ZOOMPAN
  HOTKEY_ROTATECANVAS
  HOTKEY_ZOOMIN
  HOTKEY_ZOOMOUT
  HOTKEY_LAYERUNDERMOUSE
  HOTKEY_SELECTUNDER
  HOTKEY_TOOL_SELECTION
  HOTKEY_TOOL_MOVE
  HOTKEY_TOOL_WAND
  HOTKEY_TOOL_PIPETTE
  HOTKEY_TOOL_PENCIL
  HOTKEY_TOOL_PAINTBRUSH
  HOTKEY_TOOL_ERASER
  HOTKEY_TOOL_FILL
  HOTKEY_TOOL_FORMS
  HOTKEY_TOOL_LINE
  HOTKEY_TOOL_GRADIENT
  HOTKEY_TOOL_TEXT
  HOTKEY_TOOL_MAGIC
  HOTKEY_TOOL_BLUR
  HOTKEY_TOOL_MEASURE
  HOTKEY_TOOL_TILING
  HOTKEY_TOOL_OVERLAYS
  HOTKEY_TOGGLE_PALETTE
  HOTKEY_SELECTNONE
  HOTKEY_SELECTALL
  HOTKEY_INVERTSELECTION
  HOTKEY_COPY
  HOTKEY_PASTE
  HOTKEY_FITCANVAS
  HOTKEY_MOUSELOCKX
  HOTKEY_MOUSELOCKY
  HOTKEY_OVERLAYX
  HOTKEY_OVERLAYY
  HOTKEY_FULLSCREEN
  HOTKEY_ERASE
  HOTKEY_FILLCOLOR
  HOTKEY_PAINTCOLOR
  HOTKEY_ZOOM100
  HOTKEY_FITLAYER
  HOTKEY_MOUSETOGRID
  HOTKEY_SAVEIMAGE
  HOTKEY_RESTORESCROLL
  HOTKEY_LAYERORIGIN
  HOTKEY_REFRESH
  HOTKEY_LAYERVISIBLE
  HOTKEY_CAPTUREMOUSE
  HOTKEY_MOUSEORIGIN
  ImGui::EndChild();
  ImGui::Text("You can press <CTRL> on sliders to enter a value");
  ImGui::Text("You can exit at any time (without warning) with <CTRL>+<ESC>");
  ImGui::Text("Note: On controls you can also type in e.g. *3 or +3 to change the value");
  ImGui::Separator();
  if (ImGui::Button("Close##DIALOGABOUTCLOSE")) {
    ImGui::CloseCurrentPopup();
  }
  DIALOGEND()
}

extern bool quit;

void dialogExit(bool openIt) {
  DIALOGSTART("Exit")
  ImGui::Text("Do you really want to exit?");
  ImGui::Text("Did you save all your work?");
  if (ImGui::Button("Quit##DIALOGEXITEXIT")) {
    quit = true;
    ImGui::CloseCurrentPopup();
  }
  ImGui::SameLine();
  if (ImGui::Button("Continue##DIALOGEXITCLOSE")) {
    ImGui::CloseCurrentPopup();
  }
  DIALOGEND()
}

void dialogCanvas(bool openIt) {
  static double x0=0,y0=0,x1=0,y1=0;
  if (openIt) {
    x0 = currentCanvas->canvasX0;
    y0 = currentCanvas->canvasY0;
    x1 = currentCanvas->canvasX1;
    y1 = currentCanvas->canvasY1;
  }
  DIALOGSTART("Configure canvas")
  int k;
  ImGui::PushItemWidth(64+16*2);
  k = (int)(currentCanvas->canvasX1-currentCanvas->canvasX0);ImGui::Text("Canvas width");ImGui::SameLine();if (ImGui::InputInt("##DIALOGCANVASVANVASWIDTH",&k)) {currentCanvas->canvasX1 = currentCanvas->canvasX0 + k;} else toolTip("The width of the picture in pixels");
  k = (int)(currentCanvas->canvasY1-currentCanvas->canvasY0);ImGui::Text("Canvas height");ImGui::SameLine();if (ImGui::InputInt("##DIALOGCANVASVANVASHEIGHT",&k)) {currentCanvas->canvasY1 = currentCanvas->canvasY0 + k;} else toolTip("The height of the picture in pixels");
  k = (int)(currentCanvas->canvasX0);ImGui::Text("Canvas x");ImGui::SameLine();if (ImGui::InputInt("##DIALOGCANVASVANVASX",&k)) {int v = currentCanvas->canvasX1-currentCanvas->canvasX0;currentCanvas->canvasX0 = k;currentCanvas->canvasX1 = currentCanvas->canvasX0+v;} else toolTip("The x position of the picture in pixels");
  k = (int)(currentCanvas->canvasY0);ImGui::Text("Canvas y");ImGui::SameLine();if (ImGui::InputInt("##DIALOGCANVASVANVASY",&k)) {int v = currentCanvas->canvasY1-currentCanvas->canvasY0;currentCanvas->canvasY0 = k;currentCanvas->canvasY1 = currentCanvas->canvasY0+v;} else toolTip("The y position of the picture in pixels");
  ImGui::PopItemWidth();
  double w = currentCanvas->canvasX1-currentCanvas->canvasX0;
  double h = currentCanvas->canvasY1-currentCanvas->canvasY0;
  if (w < 1) w = 1;
  if (h < 1) h = 1;
  if (ImGui::Button("tl##DIALOGCANVASTL")) {currentCanvas->canvasX0 = (int)x0;currentCanvas->canvasY0 = (int)y0;} else toolTip("Canvas is at the upper left of the current canvas");
  ImGui::SameLine();
  if (ImGui::Button("tc##DIALOGCANVASTC")) {currentCanvas->canvasX0 = (int)((x0+x1)/2-w/2);currentCanvas->canvasY0 = (int)y0;} else toolTip("Canvas is at the upper center of the current canvas");
  ImGui::SameLine();
  if (ImGui::Button("tr##DIALOGCANVASTR")) {currentCanvas->canvasX0 = (int)(x1-w);currentCanvas->canvasY0 = (int)(y0);} else toolTip("Canvas is at the upper right of the current canvas");

  if (ImGui::Button("cl##DIALOGCANVASCL")) {currentCanvas->canvasX0 = (int)(x0);currentCanvas->canvasY0 = (int)((y0+y1)/2-h/2);} else toolTip("Canvas is at the mid left of the current canvas");
  ImGui::SameLine();
  if (ImGui::Button("cc##DIALOGCANVASCC")) {currentCanvas->canvasX0 = (int)((x0+x1)/2-w/2);currentCanvas->canvasY0 = (int)((y0+y1)/2-h/2);} else toolTip("Canvas is at the center of the current canvas");
  ImGui::SameLine();
  if (ImGui::Button("cr##DIALOGCANVASCR")) {currentCanvas->canvasX0 = (int)(x1-w);currentCanvas->canvasY0 = (int)((y0+y1)/2-h/2);} else toolTip("Canvas is at the mid right of the current canvas");

  if (ImGui::Button("bl##DIALOGCANVASBL")) {currentCanvas->canvasX0 = (int)x0;currentCanvas->canvasY0 = (int)(y1-h);} else toolTip("Canvas is at the bottom left of the current canvas");
  ImGui::SameLine();
  if (ImGui::Button("bc##DIALOGCANVASBC")) {currentCanvas->canvasX0 = (int)((x0+x1)/2-w/2);currentCanvas->canvasY0 = (int)(y1-h);} else toolTip("Canvas is at the bottom center of the current canvas");
  ImGui::SameLine();
  if (ImGui::Button("br##DIALOGCANVASBR")) {currentCanvas->canvasX0 = (int)(x1-w);currentCanvas->canvasY0 = (int)(y1-h);} else toolTip("Canvas is at the bottom right of the current canvas");

  currentCanvas->canvasX1 = (int)(currentCanvas->canvasX0+w);
  currentCanvas->canvasY1 = (int)(currentCanvas->canvasY0+h);

  ImGui::PushItemWidth(64+16*2);

  ImGui::Separator();

  ImGui::Text("");
  float k2;
  k2 = (float)currentCanvas->control.pixelSizeX; ImGui::Text("Pixel size x");ImGui::SameLine();if (ImGui::InputFloat("##DIALOGCANVASPIXELSIZEX",&k2,0,0,2)) {currentCanvas->control.pixelSizeX = k2; shouldUpdateAll = true;}
  k2 = (float)currentCanvas->control.pixelSizeY; ImGui::Text("Pixel size y");ImGui::SameLine();if (ImGui::InputFloat("##DIALOGCANVASPIXELSIZEY",&k2,0,0,2)) {currentCanvas->control.pixelSizeY = k2; shouldUpdateAll = true;}

  ImGui::Text("");
  k = currentCanvas->gridStepX; ImGui::Text("Grid step x");ImGui::SameLine();if (ImGui::InputInt("##DIALOGCANVASGRIDSTEPX",&k)) {currentCanvas->gridStepX = k;} else toolTip("The size in x pixels of one grid cell");
  k = currentCanvas->gridStepY; ImGui::Text("Grid step y");ImGui::SameLine();if (ImGui::InputInt("##DIALOGCANVASGRIDSTEPY",&k)) {currentCanvas->gridStepY = k;} else toolTip("The size in y pixels of one grid cell");
  k = currentCanvas->gridOffsetX; ImGui::Text("Grid offset x");ImGui::SameLine();if (ImGui::InputInt("##DIALOGCANVASGRIDOFFSETX",&k)) {currentCanvas->gridOffsetX = k;} else toolTip("The position of the grid in pixels in x");
  k = currentCanvas->gridOffsetY; ImGui::Text("Grid offset y");ImGui::SameLine();if (ImGui::InputInt("##DIALOGCANVASGRIDOFFSETY",&k)) {currentCanvas->gridOffsetY = k;} else toolTip("The position of the grid in pixels in y");
  if (currentCanvas->gridStepX < 2) currentCanvas->gridStepX = 2;
  if (currentCanvas->gridStepY < 2) currentCanvas->gridStepY = 2;
  if (currentCanvas->gridStepX > 16384) currentCanvas->gridStepX = 16384;
  if (currentCanvas->gridStepY > 16384) currentCanvas->gridStepY = 16384;
  if (currentCanvas->gridOffsetX > 16384) currentCanvas->gridOffsetX = 16384;
  if (currentCanvas->gridOffsetY > 16384) currentCanvas->gridOffsetY = 16384;
  if (currentCanvas->gridOffsetX < -16384) currentCanvas->gridOffsetX = -16384;
  if (currentCanvas->gridOffsetY < -16384) currentCanvas->gridOffsetY = -16384;

  ImGui::PopItemWidth();

  if (ImGui::Button("Close##DIALOGCANVASCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Close with using the changes");
  DIALOGEND()
}

void dialogImageResize(bool openIt) {
  static double x0=0,y0=0,x1=0,y1=0,w=0,ow=0,h=0,oh=0;
  static bool keepAspect = true;
  static bool quantize = false;
  static double aspect = 1;
  static int interpolation = INTERPOLATION_NONE;
  if (openIt) {
    x0 = currentCanvas->canvasX0;
    y0 = currentCanvas->canvasY0;
    x1 = currentCanvas->canvasX1;
    y1 = currentCanvas->canvasY1;
    ow = x1 - x0;
    w = ow;
    oh = y1 - y0;
    h = oh;
    keepAspect = true;
    quantize = true;
    if (oh != 0) aspect = ow/oh;
  }
  DIALOGSTART("Resize image")
  noUndoMessage();
  int k;
  ImGui::Text("You may lose pixel information through resizing");
  ImGui::Text("and the layers may be rotated/resized when saving the layers!");
  ImGui::Text("");
  ImGui::PushItemWidth(64+16*2);
  k = (int)w;ImGui::Text("New image width");ImGui::SameLine();if (ImGui::InputInt("##DIALOGIMAGERESIZEWIDTH",&k)) {w = k; if (keepAspect) h = w/aspect;} else toolTip("Scale the image to this width in pixels");
  k = (int)h;ImGui::Text("New image height");ImGui::SameLine();if (ImGui::InputInt("##DIALOGIMAGERESIZEHEIGHT",&k)) {h = k; if (keepAspect) w = h*aspect;} else toolTip("Scale the image to this height in pixels");
  if (w < 1) w = 1;
  if (h < 1) h = 1;
  ImGui::PopItemWidth();
  ImGui::Text("Preserve proportions");ImGui::SameLine();ImGui::Checkbox("##DIALOGIMAGERESIZEKEEPASPECT",&keepAspect); toolTip("Keep the images x vs y ratio the same when entering new width or height");
  ImGui::Separator();
  ImGui::Text("Quantize/bake all");ImGui::SameLine();ImGui::Checkbox("##DIALOGIMAGERESIZEQUANTIZE",&quantize); toolTip("All layers loose their rotations and so on");
  ImGui::PushItemWidth(7*12);
  ImGui::Text("Interpolation");ImGui::SameLine();ImGui::Combo("##DIALOGIMAGERESIZEINTERPOLATION",&interpolation, interpolationNames, INTERPOLATION_COUNT); toolTip("The smoothing mode used at rescaling");
  ImGui::SameLine(); ImGui::Text("%s",interpolationDescs[interpolation]);
  ImGui::PopItemWidth();

  if (ImGui::Button("Resize##DIALOGIMAGERESIZEESIZE")) {
    currentCanvas->resizeCanvas(w,h,quantize,interpolation);
    ImGui::CloseCurrentPopup();
  } else toolTip("Apply the resizing");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGIMAGERESIZECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't resize the image");
  DIALOGEND()
}

void dialogExpandShrinkSelection(bool openIt) {
  static int value = 1;
  static bool shrink = false;
  if (openIt) {
    shrink = false;
    value = 1;
  }
  DIALOGSTART("Expand or shrink selection")

  ImGui::PushItemWidth(64+16*2);
  int k;
  k = value; ImGui::Text("Expand or shrink selection by pixels");ImGui::SameLine();if (ImGui::InputInt("##DIALOGSELECTIONEXPANDORSHRINKVALUE",&k)) {value = k;} else toolTip("Increase or shrink of the selection area in pixels");
  ImGui::Text("Shrink?");ImGui::SameLine();if (ImGui::Checkbox("##DIALOGSELECTIONEXPANDORSHRINKSHRINK",&shrink)) {} else toolTip("Shrinks instead of expands the area");
  if (value > 100) value = 100;
  if (value < -100) value = -100;

  if (ImGui::Button("Apply##DIALOGCANVASAPPLY")) {
    beforeUndoPoint();
    currentCanvas->expandSelection(value * (shrink ? -1 : 1));
    afterUndoPoint();
    ImGui::CloseCurrentPopup();
  } else toolTip("Apply the shrink/expand");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGCANVASCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't do any expanding/shrinking");
  DIALOGEND()
}


void dialogDeletePicture(bool openIt) {
  DIALOGSTART("Delete current picture?");
  noUndoMessage();
  ImGui::Text("Do you want to delete the current picture \"%s\"?",currentCanvas->pictureName);
  if (ImGui::Button("Delete##DIALOGDELETEPICTUREDELETE")) {
    for (int i = 0; i < (int)canvas.size(); i++) {
      if (canvas[i] == currentCanvas) {
        for (int j = 0; j < (int)canvas[i]->layers.size(); j++) if (canvas[i]->layers[j] != NULL) canvas[i]->layers[j]->colorTransform.onCanvasDelete(canvas[i]);
        delete canvas[i];
        canvas.erase(i,1);
        if (i < (int)canvas.size()) currentCanvas = canvas[i]; 
        else
        if (i-1 >= 0) currentCanvas = canvas[i-1];
      }
    }
    if (canvas.empty()) {
      addTempPicture();
      currentCanvas = canvas[0];
    }
    shouldUpdateAll = true;
    ImGui::CloseCurrentPopup();
  } else toolTip("Delete this whole picture from the program");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGDELETEPICTURECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't delete this picture");
  DIALOGEND()
}

void dialogDeleteAllPictures(bool openIt) {
  DIALOGSTART("Close all opened pictures?");
  noUndoMessage();
  ImGui::Text("Do you want to close/delete all open pictures?");
  if (ImGui::Button("Delete##DIALOGDELETEALLPICTURESDELETE")) {
    for (int i = 0; i < (int)canvas.size(); i++) {
      delete canvas[i];
    }
    canvas.clear();
    addTempPicture();
    currentCanvas = canvas[0];
    shouldUpdateAll = true;
    ImGui::CloseCurrentPopup();
  } else toolTip("Close all open pictures and free their used memory");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGDELETEALLPICTURESCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Do nothing / just let all pictures open and like they are");
  DIALOGEND()
}

void dialogAddLayer(bool openIt) {
  static char layerName[LAYERNAMEMAX];
  static int w = 0, h = 0;
  if (openIt) {
    static unsigned short counter = 0; counter++;
    sprintf(layerName,"Added %d",counter);
    w = currentCanvas->canvasX1-currentCanvas->canvasX0;
    h = currentCanvas->canvasY1-currentCanvas->canvasY0;
  }
  DIALOGSTART("Add layer");
  noUndoMessage();
  ImGui::Text("Layer name"); ImGui::SameLine(); DIALOGKEYSHERE(); ImGui::InputText("##DIALOGADDLAYERNAME",layerName,LAYERNAMEMAX); toolTip("The new layers name");
  ImGui::PushItemWidth(64+16*2);
  ImGui::Text("Layer width"); ImGui::SameLine(); ImGui::InputInt("##DIALOGADDLAYERWIDTH",&w); toolTip("The new layers width in pixels");
  ImGui::Text("Layer height"); ImGui::SameLine(); ImGui::InputInt("##DIALOGADDLAYERHEIGHT",&h); toolTip("The new layers height in pixels");
  ImGui::PopItemWidth();
  if (w < 1) w = 1;
  if (h < 1) h = 1;
  if (ImGui::Button("Add layer##DIALOGADDLAYERADD")) {
    int pos = 0;
    for (int i = 0; i < (int)currentCanvas->layers.size(); i++) {
      if (currentCanvas->layers[i]->state.active || currentCanvas->layers[i]->state.selected) {pos = i; break;}
    }
    Layer *l = new Layer();
    l->init(w,h);
    l->setLayerPos(currentCanvas->canvasX0,currentCanvas->canvasY0);
    sprintf(l->name,layerName);
    currentCanvas->insertLayer(l,pos);
    currentCanvas->setActiveLayer(pos);
    shouldUpdateAll = true;
    ImGui::CloseCurrentPopup();
  } else toolTip("Add a new layer on top of the current selected ones");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGADDLAYERCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't add a new layer");
  DIALOGEND()
}

void dialogDeleteLayers(bool openIt) {
  DIALOGSTART("Delete layers");

  Array<Layer *> layers;
  bool one = false; for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected) {one = true; layers.push_back(currentCanvas->layers[i]);}
  if (!one) for (int i2 = 0; i2 < (int)currentCanvas->layers.size(); i2++) if (currentCanvas->layers[i2]->state.active) {layers.push_back(currentCanvas->layers[i2]);}

  int l = (int)layers.size();
  for (int i3 = 0; i3 < l; i3++) {
    if (layers[i3]->sourceLayerId == 0) {
      for (int i4 = 0; i4 < (int)currentCanvas->layers.size(); i4++) {
        Layer *z = currentCanvas->layers[i4];
        if (z->sourceLayerId != 0 && z->sourceLayerId == layers[i3]->id) {
          layers.push_back(z);
        }
      }
    }
  }

  if (layers.empty()) {
    ImGui::Text("No layers selected or active");
  } else {
    noUndoMessage();
    ImGui::Text("Layers to delete");
    ImGui::BeginChild("DELETELAYERSCHILD",ImVec2((float)(main_window_xres/2),(float)(main_window_yres/3)));
    for (int i = 0; i < (int)layers.size(); i++) {
      ImGui::Text("\"%s\" %s",layers[i]->name,layers[i]->sourceLayerId != 0 ? "it's a REFERENCE":"");
    }
    ImGui::EndChild();
  }

  if (!layers.empty()) {
    if (ImGui::Button("Delete these layers##DIALOGDELETELAYERSDELETE")) {
      freeMergeLayerUndo();
      for (int i = (int)layers.size()-1; i >= 0; i--) {
        currentCanvas->eraseLayer(layers[i]);
      }
      if (!currentCanvas->layers.empty()) currentCanvas->setActiveLayer(0);
      shouldUpdateAll = true;
      ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
  } else toolTip("Delete these selected layers from the image");
  if (ImGui::Button("Close##DIALOGDELETELAYERSCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't delete these layers");
  DIALOGEND()
}

void dialogMergeDown(bool openIt) {
  DIALOGSTART("Merge down layers");

  Array<Layer *> layers;
  bool one = false; for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected) {one = true; layers.push_back(currentCanvas->layers[i]);}
  if (!one) for (int i2 = 0; i2 < (int)currentCanvas->layers.size(); i2++) if (currentCanvas->layers[i2]->state.active) {layers.push_back(currentCanvas->layers[i2]);}

  if (layers.empty()) {
    ImGui::Text("No layers selected or active");
  } else {
    noUndoMessage();
    ImGui::Text("Layers to merge");
    ImGui::BeginChild("MERGEDOWNLAYERSCHILD",ImVec2((float)(main_window_xres/2),(float)(main_window_yres/3)));
    for (int i = 0; i < (int)layers.size(); i++) {
      ImGui::Text("\"%s\"",layers[i]->name);
    }
    ImGui::EndChild();
  }

  if (!layers.empty()) {
    if (ImGui::Button("Merge down these layers##DIALOGMERGEDOWNLAYERSMERGE")) {
      beforeUndoPoint();
      currentCanvas->mergeDownLayers();
      afterUndoPoint();
      ImGui::CloseCurrentPopup();
    } else toolTip("Insert one layer out of all the selected ones and delete the selected layers");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGMERGEDOWNLAYERSCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Leave the layers as they are");
  DIALOGEND()
}

void dialogCropByCanvas(bool openIt) {
  DIALOGSTART("Delete all pixels outside the canvas");

  Array<Layer *> layers;
  bool one = false; for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected) {one = true; layers.push_back(currentCanvas->layers[i]);}
  if (!one) for (int i2 = 0; i2 < (int)currentCanvas->layers.size(); i2++) if (currentCanvas->layers[i2]->state.active) {layers.push_back(currentCanvas->layers[i2]);}

  if (layers.empty()) {
    ImGui::Text("No layers selected or active");
  } else {
    noUndoMessage();
    ImGui::Text("Layers to delete the pixels outside of canvas");
    ImGui::BeginChild("CROPBYCANVASCHILD",ImVec2((float)(main_window_xres/2),(float)(main_window_yres/3)));
    for (int i = 0; i < (int)layers.size(); i++) {
      ImGui::Text("\"%s\"",layers[i]->name);
    }
    ImGui::EndChild();
  }

  if (!layers.empty()) {
    if (ImGui::Button("Apply##DIALOGCROPLAYERSBYCANVASPROCEED")) {
      currentCanvas->cropLayersByCanvas();
      ImGui::CloseCurrentPopup();
    } else toolTip("The writes 0 in the alpha channel of all pixels outside the canvas");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGCROPLAYERSBYCANVASCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Leave the layers as they are");
  DIALOGEND()
}

void dialogInsertSVG(bool openIt, int width, int height) {
  static int w = 0, h = 0;
  static float scale = 1;
  if (openIt) {
    w = width;
    h = height;
    scale = 1;
  }
  DIALOGSTART("Insert SVG");
  ImGui::PushItemWidth(64+16*2);
  ImGui::Text("Layer width %d",(int)ceil(w*scale));
  ImGui::Text("Layer height %d",(int)ceil(h*scale));
  ImGui::Text("Scale"); ImGui::SameLine(); ImGui::InputFloat("##DIALOGINSERTSVGSCALE",&scale,0,0,2); toolTip("Scale the vector graphic by this factor"); if (scale < 0) scale = 0;
  ImGui::PopItemWidth();
  if ((int)ceil(w*scale) > 0 && (int)ceil(h*scale) > 0) {
    if (ImGui::Button("Insert##DIALOGINSERTSVGINSERT")) {
      insertSVGResized(w, h, scale);
      ImGui::CloseCurrentPopup();
    } else toolTip("Insert the vector graphic as pixel layer");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGINSERTSVGCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't insert the vector graphic");
  DIALOGEND()
}

void dialogExportLayersRaw(bool openIt) {
  static bool colorTransformOn = true;
  if (openIt) {
    colorTransformOn = true;
  }
  DIALOGSTART("Export layers raw");
  ImGui::Text("Apply postprocessing?"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGEXPORTLAYERSRAWCOLORGRADINGON",&colorTransformOn); toolTip("Apply color transformations before exporting");
  if (ImGui::Button("Save##DIALOGEXPORTLAYERSRAWEXPORT")) {
    exportLayersRaw(dialogShortPath.c_str(),dialogLongFileName.c_str(),colorTransformOn);
    ImGui::CloseCurrentPopup();
  } else toolTip("Export all the layers as single files");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGEXPORTLAYERSRAWCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't export any of these layers");
  DIALOGEND()
}

void dialogPictureInfo(bool openIt) {
  if (openIt) {
    sprintf(tempCommentBuffer,"%s",currentCanvas->comment.c_str());
  }
  DIALOGSTART("Picture info");
  int nameSize = 7*(PICTURENAMEMAX);
  ImGui::PushItemWidth((float)nameSize);
  ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(0.9f,0.9f,0.9f,1));
  ImGui::Text("Name"); ImGui::SameLine(); DIALOGKEYSHERE(); ImGui::InputText("##DIALOGPICTUREINFOPICTURENAME",currentCanvas->pictureName, PICTURENAMEMAX); toolTip("The name of the picture");
  ImGui::Text("Author"); ImGui::SameLine(); ImGui::InputText("##DIALOGPICTUREINFOAUTHOR",currentCanvas->author, PICTURENAMEMAX); toolTip("The author of that picture");
  ImGui::PopStyleColor();
  ImGui::PopItemWidth();
  ImGui::Text("Date %s",currentCanvas->timeStamp.c_str()); toolTip("Time of the creation of this image");
  ImGui::Text("Width %d", currentCanvas->canvasX1-currentCanvas->canvasX0); toolTip("The width in pixels of the image");
  ImGui::Text("Height %d", currentCanvas->canvasY1-currentCanvas->canvasY0); toolTip("The height in pixels of the image");
  ImGui::Text("Comment");
  ImGui::InputTextMultiline("##DIALOGPICTUREINFOCOMMENT", tempCommentBuffer, PICTURECOMMENTMAX); toolTip("A user comment about this picture");
  if (ImGui::Button("Close##DIALOGPICTUREINFOCLOSE")) {
    currentCanvas->comment = String(tempCommentBuffer);
    ImGui::CloseCurrentPopup();
  } else toolTip("Close and use this info");
  DIALOGEND()
}

int gradiationTextureWidth = 256;
int gradiationTextureHeight = 256;
void updateGradiationTexture(GLuint gradiationTexture, Layer *base, Layer *updated, int type, Array<int> &counts, bool squareRoots) {
  if (base == NULL || updated == NULL) return;
  if (base->width != updated->width || base->height != updated->height) return;
  Array<unsigned int> gradiationTextureContent;
  gradiationTextureContent.resize(gradiationTextureWidth*gradiationTextureHeight);
  for (int i = 0; i < (int)gradiationTextureContent.size(); i++) gradiationTextureContent[i] = 0xff000000;
  counts.resize(256*2); for (int i5 = 0; i5 < 256*2; i5++) counts[i5] = 0;
  int max_[2] = {0,0};
  for (int k0 = 0; k0 < 2; k0++) {
    Layer *l = k0 == 0 ? base : updated;
    for (int i2 = 0; i2 < l->width*l->height; i2++) {
      unsigned int col = l->pixels[i2];
      int r = col & 255;
      int g = (col>>8) & 255;
      int b = (col>>16) & 255;
      int a = (col>>24) & 255;
      int grey = (r+g+b)/3;
      int count = 0;
      switch(type) {
      case 0: {count = grey;} break;
      case 1: {count = r;} break;
      case 2: {count = g;} break;
      case 3: {count = b;} break;
      case 4: {count = a;} break;
      }
      counts[count+k0*256]++;
    }
    for (int i3 = 0; i3 < 256; i3++) {
      if (counts[i3+k0*256]>max_[k0]) max_[k0] = counts[i3+k0*256];
    }
    if (max_[k0] <= 0) max_[k0] = 1;
  }
  for (int y = 0; y < gradiationTextureHeight; y++) {
    for (int x = 0; x < gradiationTextureWidth; x++) {
      int heightHere = 255-y*256/gradiationTextureHeight;
      int xk = x * 256 / gradiationTextureWidth;
      unsigned int col = 0xff000000;
      for (int k0 = 0; k0 < 2; k0++) {
        double a = (double)counts[xk+256*k0]/max_[k0];
        if (a > 0 && squareRoots) a = sqrt(a);
        if (heightHere < a * 255) col |= k0 == 0 ? 0x000000ff : 0x0000ff00;
        gradiationTextureContent[x+y*gradiationTextureWidth] = col;
      }
    }
  }
  glBindTexture(GL_TEXTURE_2D,gradiationTexture);
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA, gradiationTextureWidth, gradiationTextureHeight, 0, GL_RGBA, GL_BYTE, &gradiationTextureContent[0]);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D,0);
}

bool showCurveCVs = false;

class CurvePoint {
public:
  int x,y;
  float dx[2],dy[2];
  CurvePoint() {x=y=0; dx[0]=dy[0]=dx[1]=dy[1]=0;}
  CurvePoint(int x, int y) {this->x=x; this->y=y; dx[0]=dy[0]=dx[1]=dy[1]=0;}
};

double bezier(double t, double p0, double p1, double p2, double p3) {
  return (1-t)*(1-t)*(1-t)*p0 + 3*(1-t)*(1-t)*t*p1 + 3*(1-t)*t*t*p2 + t*t*t*p3;
}

class Curve {
public:
  Curve() {
    selectedPoint = -1;
    selectedCV = -1;
    dragPoint = -1;
  }
  int bezierY[256];
  Array<CurvePoint> points;
  void clear() {points.clear(); selectedPoint = -1; dragPoint = -1; selectedCV = -1;}
  int selectedPoint;
  int selectedCV;
  int dragPoint;

  int getInterpolation(int x) {
    int found = -1;
    for (int i = 0; i < (int)points.size()-1; i++) {
      if (x >= points[i].x && x <= points[i+1].x) {
        found = i;
        break;
      }
    }
    if (found < 0) return 0;
    float deltaX = (float)(x - points[found].x);
    float deltaXF = (float)(points[found+1].x - points[found].x);
    if (deltaXF == 0) return points[found].x;
    if (points[found].dx[1]==0&&points[found].dy[1]==0&&points[found+1].dx[0]==0&&points[found+1].dy[0]==0)
      return (int)((points[found+1].y - points[found].y)*deltaX/deltaXF + points[found].y);
    return bezierY[x];
  } 

  void insertPoint(int x) {
    int found = -1;
    for (int i = 0; i < (int)points.size()-1; i++) {
      if (x > points[i].x && x <= points[i+1].x) {
        found = i;
        break;
      }
    }
    if (found < 0) return;
    int y = getInterpolation(x);
    points.insert(CurvePoint(x,y),found+1);
    selectedPoint = found + 1;
    dragPoint = -1;
  }

  void erasePoint(int x) {
    if (x < 1) return;
    if (x >= (int)points.size()-1) return;
    points.erase(x,1);
    selectedPoint = x-1;
    dragPoint = -1;
  }

  void generateBezier() {
#define BEZIER_TESSEL 128
    int lxi = points[0].x;
    int lyi = points[0].y;
    for (int i = 0; i < (int)points.size()-1; i++) {
      for (int j = 0; j < BEZIER_TESSEL+1; j++) {
        double bx = bezier((double)j/BEZIER_TESSEL,points[i].x,points[i].x+points[i].dx[1],points[i+1].x+points[i+1].dx[0],points[i+1].x);
        double by = bezier((double)j/BEZIER_TESSEL,points[i].y,points[i].y+points[i].dy[1],points[i+1].y+points[i+1].dy[0],points[i+1].y);
        int bxi = (int)floor(bx);
        int byi = (int)floor(by);
        int dx = bxi-lxi;
        int dy = byi-lyi;
        int d = abs(dx);
        float xp = (float)lxi;
        float yp = (float)lyi;
        float xa = (float)1;
        float ya = (float)(d>0?(float)dy/d:0);
        for (int k = 0; k < d+1; k++) {
          int xpi = (int)floor(xp);
          int ypi = (int)floor(yp);
          if (xpi>=points[i].x&&xpi<=points[i+1].x&&xpi<256) {
            bezierY[xpi] = ypi;
          }
          xp += xa;
          yp += ya;
        }
        lxi = bxi;
        lyi = byi;
      }
    }
  }
};

Curve curves[5];

void drawCurve(const ImVec2 &minB,const ImVec2 &maxB, Curve &c, int histogramCount) {
  UNUSED(maxB);
  static bool lastMouseLeft = ImGui::IsMouseDown(0);
  bool mouseLeft = ImGui::IsMouseDown(0);
  bool toolTipShown = false;
  for (int i = 0; i < (int)c.points.size()-1; i++) {
    ImVec2 p0 = ImVec2((float)(c.points[i].x), (float)(255-c.points[i].y));
    ImVec2 p1 = ImVec2((float)(c.points[i+1].x), (float)(255-c.points[i+1].y));
    p0.x += minB.x;
    p0.y += minB.y;
    p1.x += minB.x;
    p1.y += minB.y;
    if (c.points[i].dx[1]==0&&c.points[i].dy[1]==0&&c.points[i+1].dx[0]==0&&c.points[i+1].dy[0]==0) {
      ImGui::GetWindowDrawList()->AddLine(p0,p1,0xffffffff);
      if (mouseX >= p0.x && mouseX <= p1.x && ImGui::IsMouseHoveringRect(minB,maxB)) {
        if (!toolTipShown) {
          float dx = p1.x - p0.x;
          float py = p0.y;
          if (dx != 0) py = (float)((p1.y-p0.y)*(mouseX-p0.x)/dx+p0.y);
          py -= minB.y; py = 255 - py;
          toolTip("%d,%d\n%d", (int)(mouseX-minB.x),(int)py,histogramCount); toolTipShown = true;
        }
      }
    } else {
      ImVec2 last = p0;
      for (int x = c.points[i].x; x < c.points[i+1].x; x++) {
        ImVec2 p = ImVec2((float)x,(float)(255-c.bezierY[x]));
        p.x += minB.x;
        p.y += minB.y;
        ImGui::GetWindowDrawList()->AddLine(last,p,0xffffffff);
        if ((int)mouseX == (int)p.x && ImGui::IsMouseHoveringRect(minB,maxB)) {
          if (!toolTipShown) {
            float py = p.y;
            py -= minB.y; py = 255 - py;
            toolTip("%d,%d\n%d", (int)(mouseX-minB.x),(int)py,histogramCount); toolTipShown = true;
          }
        }
        last = p;
      }
      ImGui::GetWindowDrawList()->AddLine(last,p1,0xffffffff);
    }
  }
  float circleRadius = 8;
  if (!mouseLeft) {
    c.dragPoint = -1;
  }
  for (int i2 = 0; i2 < (int)c.points.size(); i2++) {
    ImVec2 p0 = ImVec2((float)(c.points[i2].x),(float)(255-c.points[i2].y));
    p0.x += minB.x;
    p0.y += minB.y;
    double dx = mouseX - p0.x;
    double dy = mouseY - p0.y;
    double d = sqrt(dx*dx+dy*dy);
    if (!showCurveCVs) {
      unsigned int col = 0xff00ffff;
      if (d < circleRadius) {
        col = 0xff008080;
        if (mouseLeft) {
          if (!lastMouseLeft) {
            c.selectedPoint = i2;
            c.selectedCV = -1;
            c.dragPoint = i2;
          }
        }
      }
      if (c.selectedPoint == i2) col = 0xffffff00;
      if (c.dragPoint == i2) col = 0xffffff80;
      ImGui::GetWindowDrawList()->AddCircle(p0,circleRadius,col);
    }
    if (showCurveCVs) {
      unsigned int col;
      ImVec2 dp;
      col = 0xff00ffff;
      dp.x = p0.x + c.points[i2].dx[0];
      dp.y = p0.y - c.points[i2].dy[0];
      dx = mouseX - dp.x; dy = mouseY - dp.y; d = sqrt(dx*dx+dy*dy);
      if (d < circleRadius && i2 > 0) {
        col = 0xff008080;
        if (mouseLeft) {
          if (!lastMouseLeft) {
            c.selectedPoint = i2;
            c.dragPoint = i2;
            c.selectedCV = 0;
          }
        }
      }
      if (c.selectedPoint == i2 && c.selectedCV == 0) col = 0xffffff00;
      ImGui::GetWindowDrawList()->AddLine(p0,dp,0xff004040);
      ImGui::GetWindowDrawList()->AddCircle(dp,4,col);
      col = 0xff00ffff;
      dp.x = p0.x + c.points[i2].dx[1];
      dp.y = p0.y - c.points[i2].dy[1];
      dx = mouseX - dp.x; dy = mouseY - dp.y; d = sqrt(dx*dx+dy*dy);
      if (d < circleRadius && i2 < (int)c.points.size() - 1 ) {
        col = 0xff008080;
        if (mouseLeft) {
          if (!lastMouseLeft) {
            c.selectedPoint = i2;
            c.dragPoint = i2;
            c.selectedCV = 1;
          }
        }
      }
      if (c.selectedPoint == i2 && c.selectedCV == 1) col = 0xffffff00;
      ImGui::GetWindowDrawList()->AddLine(p0,dp,0xff004040);
      ImGui::GetWindowDrawList()->AddCircle(dp,4,col);
    }
  }
  lastMouseLeft = mouseLeft;
}

void getGradingArrayFromCurves(unsigned char *dest) {
  for (int j = 0; j < 5; j++) {
    curves[j].generateBezier();
    for (int x = 0; x < 256; x++) {
      int v = curves[j].getInterpolation(x);
      if (v < 0) v = 0;
      if (v > 255) v = 255;
      dest[j*256+x] = (unsigned char)v;
    }
  }
}

void stringToCurves(const String &string) {
  Array<String> l; getLines(l, &string[0]);
  int currentCurve = -1;
  for (int i = 0; i < (int)l.size(); i++) {
    const String &str = l[i];
    if (str == "C") {
      currentCurve++; 
      if (currentCurve >= 5) break;
      curves[currentCurve].points.clear();
      continue;
    }
    CurvePoint c; CurvePoint *p = &c;
    if (sscanf(&str[0],"P %d %d %f %f %f %f",&p->x,&p->y,&p->dx[0],&p->dy[0],&p->dx[1],&p->dy[1]) == 6) {
      if (currentCurve >= 0) curves[currentCurve].points.push_back(c);
    }
  }
}

String stringFromCurves() {
  String ret;
  for (int i = 0; i < 5; i++) {
    Curve *c = &curves[i];
    ret += "C\n";
    for (int j = 0; j < (int)c->points.size(); j++) {
      CurvePoint *p = &c->points[j];
      sprintf(tempBuffer,"P %d %d %.02f %.02f %.02f %.02f\n",p->x,p->y,p->dx[0],p->dy[0],p->dx[1],p->dy[1]);
      ret += String(tempBuffer);
    }
  }
  return ret;
}

void applyColorGradingCurves(Layer *dest, Layer *source) {
  if (locked(dest,LOCK_ANY)) return;
  if (dest->width != source->width || dest->height != source->height) return;
  Array<unsigned char> vals; vals.resize(5*256); getGradingArrayFromCurves(&vals[0]);
  bool hasSelection = dest->hasSelection();
  for (int i = 0; i < dest->width*dest->height; i++) {
    if ((!hasSelection)||(dest->pixelStates[i] & PIXELSTATE_SELECTED)) {
      unsigned int colS = source->pixels[i];
      int r = colS & 255;
      int g = (colS>>8) & 255;
      int b = (colS>>16) & 255;
      int a = (colS>>24) & 255;
      int rs = r;
      int gs = g;
      int bs = b;
      r = (int)vals[1*256+rs];
      g = (int)vals[2*256+gs];
      b = (int)vals[3*256+bs];
      a = (int)vals[4*256+a];
      r += (int)vals[0*256+rs]-rs;
      g += (int)vals[0*256+gs]-gs;
      b += (int)vals[0*256+bs]-bs;
      if (r < 0) r = 0;
      if (g < 0) g = 0;
      if (b < 0) b = 0;
      if (a < 0) a = 0;
      if (r > 255) r = 255;
      if (g > 255) g = 255;
      if (b > 255) b = 255;
      if (a > 255) a = 255;
      dest->pixels[i] = r | (g<<8) | (b<<16) | (a<<24);
    }
  }
}

void dialogPreview(Layer *l0, Layer *l1) {
  Layer *l2;
  Array<unsigned int> image;
  image.resize(dialogPreviewTextureWidth*dialogPreviewTextureHeight);
  glBindTexture(GL_TEXTURE_2D,dialogPreviewTexture[0]);
  l2 = l0;
  for (int y = 0; y < dialogPreviewTextureHeight; y++) {
    for (int x = 0; x < dialogPreviewTextureWidth; x++) {
      unsigned int col = 0xff000000;
      if (l2 != NULL) {
        int sx = x * l2->width / dialogPreviewTextureWidth;
        int sy = y * l2->height / dialogPreviewTextureHeight;
        if ((unsigned int)sx < (unsigned int)l2->width && (unsigned int)sy < (unsigned int)l2->height) col = l2->pixels[sx+sy*l2->width];
      }
      image[x+y*dialogPreviewTextureWidth] = col;
    }
  }
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA, dialogPreviewTextureWidth, dialogPreviewTextureHeight, 0, GL_RGBA, GL_BYTE, &image[0]);
  glBindTexture(GL_TEXTURE_2D,dialogPreviewTexture[1]);
  l2 = l1;
  {for (int y = 0; y < dialogPreviewTextureHeight; y++) {
    for (int x = 0; x < dialogPreviewTextureWidth; x++) {
      unsigned int col = 0xff000000;
      if (l2 != NULL) {
        int sx = x * l2->width / dialogPreviewTextureWidth;
        int sy = y * l2->height / dialogPreviewTextureHeight;
        if ((unsigned int)sx < (unsigned int)l2->width && (unsigned int)sy < (unsigned int)l2->height) col = l2->pixels[sx+sy*l2->width];
      }
      image[x+y*dialogPreviewTextureWidth] = col;
    }
  }}
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA, dialogPreviewTextureWidth, dialogPreviewTextureHeight, 0, GL_RGBA, GL_BYTE, &image[0]);
  glBindTexture(GL_TEXTURE_2D,0);
  double a = main_window_yres == 0 || aspectRatio == 0 ? 1 : 1.0/aspectRatio * main_window_xres / main_window_yres;
  int dialogPreviewTextureWidth2 = (int)(dialogPreviewTextureWidth * a);
  ImGui::Image((ImTextureID)dialogPreviewTexture[0],ImVec2((float)dialogPreviewTextureWidth2, (float)dialogPreviewTextureHeight));
  ImGui::SameLine();
  ImGui::Image((ImTextureID)dialogPreviewTexture[1],ImVec2((float)dialogPreviewTextureWidth2, (float)dialogPreviewTextureHeight));
}

#define DIALOGPREVIEW(__layerAfter__, __layerBefore__) dialogPreview(__layerAfter__,__layerBefore__);

ColorTransform *gradientCurvesToColorTransform = NULL;

void dialogGradiationCurves(bool openIt) {
  static String curveBefore = "";
  static GLuint gradiationTexture = 0;
  static int gradiationChannel = 0;
  static bool updateGradientCurvesPreview = false;
  static const char *channelNames[5] = {"All","Red","Green","Blue","Alpha"};
  static Layer *clone = NULL;
  static Array<int> histogram;
  static bool showCurveBetter = false;
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static Layer *hg = NULL;
  if (openIt) {
    hg = l;
    showCurveCVs = false;
    beforeUndoPoint();
    gradiationChannel = 0;
    if (gradiationTexture != 0) {glDeleteTextures(1,&gradiationTexture); gradiationTexture = 0;}
    glGenTextures(1,&gradiationTexture);
    updateGradiationTexture(gradiationTexture,l,l,gradiationChannel,histogram,showCurveBetter);
    if (!reOpen) {
      for (int i = 0; i < 5; i++) {
        curves[i].clear();
        curves[i].points.push_back(CurvePoint(0,0));
        curves[i].points.push_back(CurvePoint(255,255));
      }
      if (gradientCurvesToColorTransform == NULL) {
        if (clone != NULL) {delete clone; clone = NULL;}
        clone = l->clone();
        hg = clone; // the layer taken for the histogram counts
      } else {
        curveBefore = gradientCurvesToColorTransform->gradientCurves;
        stringToCurves(curveBefore);
      }
    }
    reOpen = false;
    updateGradientCurvesPreview = true;
  }
  DIALOGSTART("Gradiation curves");
  dialogLoadSaveOff = true; dialogLoadSave(false,DIALOG_NONE);

  if (roundButton("Reset##DIALOGGRADIATIONRESET",true)) {
    for (int i = 0; i < 5; i++) {
      curves[i].clear();
      curves[i].points.push_back(CurvePoint(0,0));
      curves[i].points.push_back(CurvePoint(255,255));
    }
    updateGradientCurvesPreview = true;
  } else toolTip("Clear the settings to the normal state");
  ImGui::SameLine(); 
  if (roundButton("Load##DIALOGGRADIATIONLOAD",true)) {
    dialogLoadSave(true,DIALOG_LOADGRADIENTCURVES);
  } else toolTip("Load a curve");
  ImGui::SameLine(); 
  if (roundButton("Save##DIALOGGRADIATIONLOAD",true)) {
    dialogLoadSave(true,DIALOG_SAVEGRADIENTCURVES);
  } else toolTip("Save this curve");
  ImGui::BeginChild("DIALOGGRADIENTCURVESCHILD",ImVec2((float)gradiationTextureWidth,(float)gradiationTextureHeight));
  ImGui::Image((ImTextureID)gradiationTexture,ImVec2((float)gradiationTextureWidth,(float)gradiationTextureHeight));
  ImVec2 minB = ImGui::GetItemRectMin();
  ImVec2 maxB = ImGui::GetItemRectMax();
  int histo = 0;
  if (maxB.x - minB.x > 0) {
    int mx2 = (int)(mouseX - minB.x);
    if (mx2 >= 0 && mx2 < (int)histogram.size()) histo = histogram[mx2];
  }
  drawCurve(minB,maxB,curves[gradiationChannel],histo);
  ImGui::EndChild();

  if (gradientCurvesToColorTransform == NULL) {ImGui::SameLine(); DIALOGPREVIEW(l,clone);}

  ImVec2 minB2 = minB;
  minB2.x -= 1;
  minB2.y -= 1;
  ImGui::GetWindowDrawList()->AddRect(minB2,maxB,0xff808080);
  ImGui::PushItemWidth(64+16*2);
  int colorIndex = (int)((mouseX - minB.x)*256/(maxB.x-minB.x));
  int colorValue = (int)(255-(mouseY - minB.y)*256/(maxB.y-minB.y));
  if (colorIndex < 0) colorIndex = 0;
  if (colorValue < 0) colorValue = 0;
  if (colorIndex > 255) colorIndex = 255;
  if (colorValue > 255) colorValue = 255;
  int colorIndex2 = colorIndex;
  int colorValue2 = colorValue;
  Curve &c = curves[gradiationChannel];
  if ((unsigned int)c.selectedPoint < c.points.size()) {
    CurvePoint &p = c.points[c.selectedPoint];
    colorIndex2 = p.x;
    colorValue2 = p.y;
  }
  bool pointUpdated = false;
  ImGui::Text("Index"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGGRADIATIONINDEX",&colorIndex2,1,1)) {colorIndex = colorIndex2; colorValue = colorValue2; pointUpdated = true;} else toolTip("The selected curve point");
  ImGui::SameLine(); ImGui::Text("Value"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGGRADIATIONVALUE",&colorValue2,1,1)) {colorIndex = colorIndex2; colorValue = colorValue2; pointUpdated = true;} else toolTip("The selected points height");
  if (colorIndex < 0) colorIndex = 0;
  if (colorValue < 0) colorValue = 0;
  if (colorIndex > 255) colorIndex = 255;
  if (colorValue > 255) colorValue = 255;
  if (pointUpdated) {
    updateGradientCurvesPreview = true;
    CurvePoint &p = c.points[c.selectedPoint];
    if (c.selectedPoint == 0 || c.selectedPoint == (int)c.points.size()-1) {
      p.y = colorValue;
    } else {
      CurvePoint &pm = c.points[c.selectedPoint-1];
      CurvePoint &pp = c.points[c.selectedPoint+1];
      if (colorIndex >= pp.x) colorIndex = pp.x-1;
      if (colorIndex <= pm.x) colorIndex = pm.x+1;
      p.x = colorIndex;
      p.y = colorValue;
    }
  }

  if ((unsigned int)c.dragPoint < c.points.size()) {
    CurvePoint &p = c.points[c.dragPoint];
    updateGradientCurvesPreview = true;
    if (c.selectedCV < 0) {
      if (c.dragPoint == 0 || c.dragPoint == (int)c.points.size()-1) {
        p.y = colorValue;
      } else {
        CurvePoint &pm = c.points[c.dragPoint-1];
        CurvePoint &pp = c.points[c.dragPoint+1];
        if (colorIndex >= pp.x) colorIndex = pp.x-1;
        if (colorIndex <= pm.x) colorIndex = pm.x+1;
        p.x = colorIndex;
        p.y = colorValue;
      }
    } else {
      p.dx[c.selectedCV] = (float)(colorIndex - p.x);
      p.dy[c.selectedCV] = (float)(colorValue - p.y);
    }
  }

  if (ImGui::IsMouseClicked(1)) {
    if (c.dragPoint<0&&(!showCurveCVs))
      c.insertPoint((int)(mouseX-minB.x));
  }

  dialogNoMove = false;
  for (int i = 0; i < 5; i++) if (curves[i].dragPoint>=0) dialogNoMove = true;
  ImGui::Text("CVs"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGGRADIATIONCVS",&showCurveCVs); toolTip("Show bezier curve handles");
  ImGui::SameLine(); ImGui::Text("Channel");ImGui::SameLine(); if (ImGui::Combo("##DIALOGGRADIATIONCHANNEL",&gradiationChannel, channelNames, 5)) {updateGradiationTexture(gradiationTexture,hg,l,gradiationChannel,histogram,showCurveBetter);} else toolTip("Show the curve for a color channel");
  ImGui::PopItemWidth();
  ImGui::SameLine(); if (roundButton("Delete##DIALOGGRADIATIONDELETE",c.selectedPoint>0 && c.selectedPoint<(int)c.points.size()-1)) {c.erasePoint(c.selectedPoint); updateGradientCurvesPreview = true;} else toolTip("Delete this curve point");
  ImGui::SameLine(); ImGui::Text("Sqrt"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGGRADIATIONBETTER",&showCurveBetter)) {updateGradiationTexture(gradiationTexture,hg,l,gradiationChannel,histogram,showCurveBetter);} toolTip("Histogram shows squareroots as red columns");

  static bool lastMouseLeft = ImGui::IsMouseDown(0);
  bool mouseLeft = ImGui::IsMouseDown(0);
  if ((!mouseLeft) && lastMouseLeft && hg != l) {updateGradiationTexture(gradiationTexture,hg,l,gradiationChannel,histogram,showCurveBetter);}
  lastMouseLeft = mouseLeft;

  if (shouldUpdateAll) updateGradientCurvesPreview = true;

  if (updateGradientCurvesPreview) {
    if (gradientCurvesToColorTransform == NULL) {
      updateGradientCurvesPreview = false;
      applyColorGradingCurves(l,clone);
      repaintLayer(l,true);
    } else {
      String c = stringFromCurves();
      gradientCurvesToColorTransform->gradientCurves = c;
      gradientCurvesToColorTransform->shouldUpdate = true;
      repaintLayer(l,true);
    }
  }

  if (ImGui::Button("Apply##DIALOGGRADIATIONCURVEAPPLY")) {
    if (gradientCurvesToColorTransform == NULL) {
      if (clone != NULL) {delete clone; clone = NULL;}
    }
    dialogNoMove = false;
    if (gradiationTexture != 0) {glDeleteTextures(1,&gradiationTexture); gradiationTexture = 0;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
    gradientCurvesToColorTransform = NULL;
  } else toolTip("Update the graphics with the curves");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGGRADIATIONCURVESCLOSE")) {
    if (gradientCurvesToColorTransform == NULL) {
      if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
      if (clone != NULL) {delete clone; clone = NULL;}
    } else {
      curveBefore = gradientCurvesToColorTransform->gradientCurves;
    }
    dialogNoMove = false;
    if (gradiationTexture != 0) {glDeleteTextures(1,&gradiationTexture); gradiationTexture = 0;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    gradientCurvesToColorTransform = NULL;
  } else toolTip("Don't update the graphics");

  DIALOGEND()
}

void dialogColorBalance(bool openIt) {
  static Layer *clone = NULL;
  static int channel = 0;
  static float colorBalanceR[3];
  static float colorBalanceG[3];
  static float colorBalanceB[3];
  static bool keepLuminance = true;
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static bool updateImage = false;
  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    channel = 1;
    for (int i = 0; i < 3; i++) {
      colorBalanceR[i] = 0;
      colorBalanceG[i] = 0;
      colorBalanceB[i] = 0;
    }
    keepLuminance = true;
    updateImage = true;
  }
  DIALOGSTART("Color balance");
  DIALOGPREVIEW(l,clone);

  float *k;
  ImGui::PushItemWidth(200);
  k = &colorBalanceR[channel]; ImGui::Text("purple - red - yellow"); if (ImGui::SliderFloat("##DIALOGCOLORBALANCEPRY",k,-1,1)) {updateImage = true;} else toolTip("Shift the colors in that direction"); if (*k<-1) *k = -1; if (*k>1) *k = 1;
  k = &colorBalanceG[channel]; ImGui::Text("yellow - green - cyan"); if (ImGui::SliderFloat("##DIALOGCOLORBALANCEGYC",k,-1,1)) {updateImage = true;} else toolTip("Shift the colors in that direction"); if (*k<-1) *k = -1; if (*k>1) *k = 1;
  k = &colorBalanceB[channel]; ImGui::Text("cyan - blue - purple"); if (ImGui::SliderFloat("##DIALOGCOLORBALANCECBP",k,-1,1)) {updateImage = true;} else toolTip("Shift the colors in that direction"); if (*k<-1) *k = -1; if (*k>1) *k = 1;
  ImGui::Text("");   
  ImGui::Text("Shadows"); ImGui::SameLine(); ImGui::RadioButton("##DIALOGCOLORBALANCECHANNEL0", &channel, 0); toolTip("Update the lower part of the colors by that");
  ImGui::Text("Mids"); ImGui::SameLine(); ImGui::RadioButton("##DIALOGCOLORBALANCECHANNEL1", &channel, 1); toolTip("Update the middle part of the colors by that");
  ImGui::Text("Lights"); ImGui::SameLine(); ImGui::RadioButton("##DIALOGCOLORBALANCECHANNEL2", &channel, 2); toolTip("Update the upper part of the colors by that");
  ImGui::Text("Keep luminance"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGCOLORBALANCEKEEPLUMINANCE", &keepLuminance)) {updateImage = true;} else toolTip("Keep the luminance of the source color");
  ImGui::PopItemWidth();

  if (updateImage && (!ImGui::IsAnyItemActive())) {
    if ((!locked(l,LOCK_ANY)) && l->height == clone->height && l->width == clone->width) {
      bool hasSelection = l->hasSelection();
      for (int i = 0; i < l->width * l->height; i++) {
        if ((!hasSelection) || (l->pixelStates[i] & PIXELSTATE_SELECTED)) {
          unsigned int col = clone->pixels[i];
          float r = (float)(col & 255);
          float g = (float)((col>>8) & 255);
          float b = (float)((col>>16) & 255);
          float lumaStart = (float)((r+g+b)/3.0);
          float rd = 0;
          float gd = 0;
          float bd = 0;
          float s;
          for (int j = 0; j < 3; j++) {
            float ra = 0, ga = 0, ba = 0;
            s = colorBalanceR[j]; ra += r; if (s>0) {ga += r * s;} else {ba += r * -s;}
            s = colorBalanceG[j]; ga += g; if (s>0) {ba += g * s;} else {ra += g * -s;}
            s = colorBalanceB[j]; ba += b; if (s>0) {ra += b * s;} else {ga += b * -s;}
            float f = lumaStart/255.f;
            switch(j) {
            case 0: {f = (float)(1-f*2);} break;
            case 1: {f = (float)(1-fabs(f-0.5)*2);} break;
            case 2: {f = (float)(1-(1-f)*2);} break;
            }
            if (f < 0) f = 0;
            if (f > 1) f = 1;
            rd += ra * f;
            gd += ga * f;
            bd += ba * f;
          }
          r = rd;
          g = gd;
          b = bd;
          float lumaEnd =  (float)((r+g+b)/3.0);
          if (keepLuminance && lumaEnd != 0) {
            r *= lumaStart/lumaEnd;
            g *= lumaStart/lumaEnd;
            b *= lumaStart/lumaEnd;
          }
          int a = (col >> 24) & 255;
          int ri = (int)r;
          int gi = (int)g;
          int bi = (int)b;
          if (ri < 0) ri = 0; 
          if (ri > 255) ri = 255;
          if (gi < 0) gi = 0; 
          if (gi > 255) gi = 255;
          if (bi < 0) bi = 0; 
          if (bi > 255) bi = 255;
          l->pixels[i] = ri|(gi<<8)|(bi<<16)|(a<<24);        
        }
      }
      repaintLayer(l,true);
    }
    updateImage = false;
  }

  if (ImGui::Button("Apply##DIALOGCOLORBALANCEAPPLY")) {
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  } else toolTip("Update the colors of the graphics");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGCOLORBALANCECLOSE")) {
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Don't update the graphics");
  DIALOGEND()
}

enum BLURTYPES {
  BLURTYPE_GAUSS = 0,
  BLURTYPE_BOX = 1,
  BLURTYPE_RADIAL = 2,
  BLURTYPE_ITERATIVE = 3,
  BLURTYPE_MEDIAN = 4,
  BLURTYPE_CONTOURMEDIAN = 5,
  BLURTYPE_COUNT = 6
};

void dialogBlur(bool openIt) {
  static Layer *clone = NULL;
  static Layer *restoreClone = NULL;
  static int boxWidth = 4;
  static int boxHeight = 4;
  static float gaussX = 2;
  static float  gaussY = 2;
  static float radialAngle = 0;
  static float radialSize = 4;
  static int iterativeSteps = 1;
  static int medianWidth = 4;
  static int medianHeight = 4;
  static int blurType = BLURTYPE_GAUSS;
  static const char *blurTypes[BLURTYPE_COUNT] = {"Gauss blur", "Box blur", "Radial blur","Iterative", "Median", "Contour median"};
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static int maxBlurPixels = 100;
  static int maxMedianPixels = 30;
  static float bilateralMedianThreshold = 64;
  static bool medianCircular = false;
  static bool medianContours = false;
  static bool highPass = false;
  static bool updatedValues = false;
  static int increaseLayerWidth = 0;
  static int increaseLayerHeight = 0;

  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    if (restoreClone != NULL) {delete restoreClone; restoreClone = NULL;}
    clone = l->clone();
    restoreClone = l->clone();
    updatedValues = true;
  }
  DIALOGSTART("Blur");

  ImGui::PushItemWidth(7*15);
  ImGui::Text("Type");ImGui::SameLine(); if (ImGui::Combo("##DIALOGBLURTYPE",&blurType, blurTypes, BLURTYPE_COUNT)) {updatedValues = true;} else toolTip("The type of blur to apply");
  ImGui::PopItemWidth();

  ImGui::PushItemWidth(64);

  bool test = roundButton("Preview##DIALOGBLURTEST",true);

  switch(blurType) {
    case BLURTYPE_BOX: {
      ImGui::Text("Box blur settings");
      ImGui::Text("Radius X"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGBLURBOXWIDTH",&boxWidth,0,0)) {updatedValues = true;} else toolTip("The rectangular blur width/2"); if (boxWidth<0) boxWidth = 0; if (boxWidth>maxBlurPixels) boxWidth = maxBlurPixels;
      ImGui::Text("Radius Y"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGBLURBOXHEIGHT",&boxHeight,0,0)) {updatedValues = true;} else toolTip("The rectangular blur height/2"); if (boxHeight<0) boxHeight = 0; if (boxHeight>maxBlurPixels) boxHeight = maxBlurPixels;
      increaseLayerWidth = boxWidth;
      increaseLayerHeight = boxHeight;
    } break;
    case BLURTYPE_RADIAL: {
      ImGui::Text("Radial blur settings");
      ImGui::PushItemWidth(360);
      ImGui::Text("Angle"); ImGui::SameLine(); if (ImGui::SliderFloat("##DIALOGBLURRADIALANGLE",&radialAngle,0,360)) {updatedValues = true;} else toolTip("The direction in which to blur"); if (radialAngle<0) radialAngle = 0; if (radialAngle>360) radialAngle = 360;
      ImGui::PopItemWidth();
      ImGui::Text("Radius"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGBLURRADIALRADIUS",&radialSize,0,0,0)) {updatedValues = true;} else toolTip("The length of one streak of the blur"); if (radialSize<0) radialSize = 0; if (radialSize>maxBlurPixels) radialSize = (float)maxBlurPixels;
      increaseLayerWidth = (int)(radialSize+1);
      increaseLayerHeight = (int)(radialSize+1);
    } break;
    case BLURTYPE_GAUSS: {
      ImGui::Text("Gauss blur settings");
      ImGui::Text("Radius X"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGBLURGAUSSX",&gaussX,0,0,2)) {updatedValues = true;} else toolTip("The width of the gaussian blur cell"); if (gaussX<0) gaussX = 0; if (gaussX>16384) gaussX = 16384;
      ImGui::Text("Radius Y"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGBLURGAUSSY",&gaussY,0,0,2)) {updatedValues = true;} else toolTip("The height of the gaussian blur cell"); if (gaussY<0) gaussY = 0; if (gaussY>16384) gaussY = 16384;
      increaseLayerWidth = (int)(gaussX+1);
      increaseLayerHeight = (int)(gaussY+1);
    } break;
    case BLURTYPE_ITERATIVE: {
      ImGui::Text("Iterative blur settings");
      ImGui::Text("Steps"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGBLURITERATIVE",&iterativeSteps,0,0)) {updatedValues = true;} else toolTip("How many steps of pixel merging"); if (iterativeSteps<0) iterativeSteps = 0; if (iterativeSteps>32) iterativeSteps = 32;
      increaseLayerWidth = 4;
      increaseLayerHeight = 4;
    } break;
    case BLURTYPE_MEDIAN: {
      ImGui::Text("Median blur settings");
      ImGui::Text("Circular"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGBLURMEDIANCIRCULAR",&medianCircular)) {updatedValues = true;} else toolTip("This changes from box filter to some sort of round shape, maybe smoother.");
      ImGui::Text("Radius X"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGBLURMEDIANWIDTH",&medianWidth,0,0)) {updatedValues = true;} else toolTip("The rectangular blur width/2"); if (medianWidth<0) medianWidth = 0; if (medianWidth>maxMedianPixels) medianWidth = maxMedianPixels;
      ImGui::Text("Radius Y"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGBLURMEDIANHEIGHT",&medianHeight,0,0)) {updatedValues = true;} else toolTip("The rectangular blur height/2"); if (medianHeight<0) medianHeight = 0; if (medianHeight>maxMedianPixels) medianHeight = maxMedianPixels;
      ImGui::Text("Keep selection area contours"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGBLURMEDIANCONTOURS",&medianContours)) {updatedValues = true;} else toolTip("Doesn't take pixels outside the selected area into account");
      increaseLayerWidth = medianWidth;
      increaseLayerHeight = medianHeight;
    } break;
    case BLURTYPE_CONTOURMEDIAN: {
      ImGui::Text("Contour median blur settings");
      ImGui::Text("Circular"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGBLURMEDIANCIRCULAR",&medianCircular)) {updatedValues = true;} else toolTip("This changes from box filter to some sort of round shape, maybe smoother.");
      ImGui::Text("Radius X"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGBLURMEDIANWIDTH",&medianWidth,0,0)) {updatedValues = true;} else toolTip("The rectangular blur width/2"); if (medianWidth<0) medianWidth = 0; if (medianWidth>maxMedianPixels) medianWidth = maxMedianPixels;
      ImGui::Text("Radius Y"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGBLURMEDIANHEIGHT",&medianHeight,0,0)) {updatedValues = true;} else toolTip("The rectangular blur height/2"); if (medianHeight<0) medianHeight = 0; if (medianHeight>maxMedianPixels) medianHeight = maxMedianPixels;
      ImGui::Text("Keep selection area contours"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGBLURMEDIANCONTOURS",&medianContours)) {updatedValues = true;} else toolTip("Doesn't take pixels outside the selected area into account");
      ImGui::Separator();
      ImGui::Text("Max channel difference"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGBLURMEDIANBILATERALTHRESH",&bilateralMedianThreshold,0,2)) {updatedValues = true;} else toolTip("How much a channel (R/G/B) can differ to be accepted"); if (bilateralMedianThreshold<0) bilateralMedianThreshold = 0; if (bilateralMedianThreshold>256) bilateralMedianThreshold = 256;
      increaseLayerWidth = medianWidth;
      increaseLayerHeight = medianHeight;
    } break;
  }
  ImGui::Separator();
  ImGui::Text("Just get the highpass"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGBLURHIGHPASS",&highPass)) {updatedValues = true;} else toolTip("Gets the highpass (range -128..127) instead of the blur. Use layer mode \"Addsub\" to add it to the blur again.");
  ImGui::PopItemWidth();

  bool apply = false;
  if (ImGui::Button("Apply##DIALOGBLURAPPLY")) {
    apply = true;
  } else toolTip("Apply this blur to the layer");

  if (test||(apply && updatedValues)) {
    if (clone->width == l->width && clone->height == l->height && (!locked(l,LOCK_ANY))) {
      updatedValues = false;
      bool layerIncrease = !l->hasSelection();
      if (layerIncrease) {
        l->enlargenLayerBy(increaseLayerWidth, increaseLayerHeight, increaseLayerWidth, increaseLayerHeight);
        clone->enlargenLayerBy(increaseLayerWidth, increaseLayerHeight, increaseLayerWidth, increaseLayerHeight);
      }
      beforePaintOnAlpha(l);
      switch(blurType) {
        case BLURTYPE_BOX: {filterBoxBlur(l->pixels,clone->pixels, l->width, l->height, boxWidth, boxHeight,l->pixelStates,l->hasSelection());} break;
        case BLURTYPE_RADIAL: {filterRadialBlur(l->pixels,clone->pixels, l->width, l->height, radialAngle, radialSize,l->pixelStates,l->hasSelection());} break;
        case BLURTYPE_GAUSS: {filterGaussBlur(l->pixels,clone->pixels, l->width, l->height, gaussX, gaussY,l->pixelStates,l->hasSelection());} break;
        case BLURTYPE_ITERATIVE: {filterIterativeBlur(l->pixels,clone->pixels, l->width, l->height, iterativeSteps, l->pixelStates,l->hasSelection());} break;
        case BLURTYPE_MEDIAN: {filterMedianBlur(l->pixels,clone->pixels, l->width, l->height, medianWidth, medianHeight,l->pixelStates,l->hasSelection(), medianCircular, medianContours, false, 0);} break;
        case BLURTYPE_CONTOURMEDIAN: {filterMedianBlur(l->pixels,clone->pixels, l->width, l->height, medianWidth, medianHeight,l->pixelStates,l->hasSelection(), medianCircular, medianContours, true, bilateralMedianThreshold);} break;
      }
      if (escapeWasPressed) {apply = false; escapeWasPressed = false;}
      if (highPass) {
        filterSubtract(l->pixels,clone->pixels,l->pixels,l->width,l->height);
        filterSetAlpha(l->pixels,l->width,l->height,255);
      }
      afterPaintOnAlpha(l);
      if (layerIncrease) {
        cropTwo(l, clone);
      }
      repaintLayer(l,true);
    }
  }

  if (apply) {
    if (clone != NULL) {delete clone; clone = NULL;}
    if (restoreClone != NULL) {delete restoreClone; restoreClone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  }
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGBLURCLOSE")) {
    if (!locked(l,LOCK_ANY)) {l->getContentFromOtherLayer(restoreClone);l->transform = restoreClone->transform;}
    if (clone != NULL) {delete clone; clone = NULL;}
    if (restoreClone != NULL) {delete restoreClone; restoreClone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Don't apply a blur here");
  DIALOGEND()
}

void dialogPixelate(bool openIt) {
  static int cellSizeX = 16;
  static int cellSizeY = 16;
  if (openIt) {
  }
  DIALOGSTART("Pixelate");

  ImGui::PushItemWidth(64);
  ImGui::Text("Cell size x"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGPIXELATECELLSIZEX",&cellSizeX,0,0)) {;} else toolTip("How big a pixelation cell is in x(width) pixels"); if (cellSizeX < 1) cellSizeX = 1;
  ImGui::Text("Cell size y"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGPIXELATECELLSIZEY",&cellSizeY,0,0)) {;} else toolTip("How big a pixelation cell is in y(height) pixels"); if (cellSizeY < 1) cellSizeY = 1;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGPIXELATEAPPLY")) {
    filterPixelate(cellSizeX, cellSizeY);
    ImGui::CloseCurrentPopup();
  } else toolTip("Apply the pixelation");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGPIXELATECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't apply a pixelation here");
  DIALOGEND()
}

void dialogGlow(bool openIt) {
  static Layer *clone = NULL;
  static float gaussX = 16;
  static float  gaussY = 16;
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static bool updateBlur = false;

  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    updateBlur = false;
  }
  DIALOGSTART("Turn to glow");
  if (roundButton("Preview##DIALOGGLOWPREVIEW",true)) {updateBlur = true;}
  ImGui::PushItemWidth(64);
  ImGui::Text("Radius X"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGGLOWGAUSSX",&gaussX,0,0,2)) {;} else toolTip("The gauss cell width of the smoothing"); if (gaussX<1) gaussX = 1; if (gaussX>16384) gaussX = 16384;
  ImGui::Text("Radius Y"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGGLOWGAUSSY",&gaussY,0,0,2)) {;} else toolTip("The gauss cell height of the smoothing"); if (gaussY<1) gaussY = 1; if (gaussY>16384) gaussY = 16384;
  ImGui::PopItemWidth();

  bool apply = false;
  if (ImGui::Button("Apply##DIALOGGLOWAPPLY")) {apply = true;}

  if (updateBlur || apply) {
    updateBlur = false;
    if (clone->width == l->width && clone->height == l->height && (!locked(l,LOCK_ANY))) {
      filterGaussBlur(l->pixels,clone->pixels, l->width, l->height, gaussX, gaussY,l->pixelStates,l->hasSelection());
      if (escapeWasPressed) {apply = false; escapeWasPressed = false;} else {
        l->greyScale();
      }
      repaintLayer(l,true);
    }
  }

  if (apply) {
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  } else toolTip("Make this layer into a greyscale glow layer");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGGLOWCLOSE")) {
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Don't change this layer");
  DIALOGEND()
}

void dialogEmboss(bool openIt) {
  static Layer *clone = NULL;
  static float angle = 0;
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;

  static bool updateEmboss = false;

  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    angle = 0;
    updateEmboss = true;
  }
  DIALOGSTART("Emboss");

  ImGui::PushItemWidth(360);
  ImGui::Text("Angle"); ImGui::SameLine(); if (ImGui::SliderFloat("##DIALOGEMBOSSANGLE",&angle,0,360)) {updateEmboss = true;} else toolTip("The direction of light onto this relief"); if (angle<0) angle = 0; if (angle>360) angle = 360;
  ImGui::PopItemWidth();
  
  if (updateEmboss) {
    if (!ImGui::IsAnyItemActive()) {
      updateEmboss = false;
      if (clone->width == l->width && clone->height == l->height && (!locked(l,LOCK_ANY))) {
        beforePaintOnAlpha(l);
        filterEmboss(l->pixels,clone->pixels, l->width, l->height, angle, l->pixelStates,l->hasSelection());
        afterPaintOnAlpha(l);
        repaintLayer(l,true);
      }
    }
  }

  if (ImGui::Button("Apply##DIALOGEMBOSSAPPLY")) {
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  } else toolTip("Make this layer into a relief");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGEMBOSSCLOSE")) {
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Don't update this layer");
  DIALOGEND()
}

void dialogContrastAndBrightness(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static Layer *clone = NULL;
  static ColorTransform colorTransform;
  if (openIt) {
    beforeUndoPoint();
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    colorTransform.premul = l->mode == LAYERMODE_PREMULTIPLIEDALPHA;
    colorTransform.shouldUpdate = true;
  }
  DIALOGSTART("Contrast and brightness");
  if (roundButton("Reset##DIALOGCONTRASTANDBRIGHTNESSRESET",true)) colorTransform.reset();

  float *v = NULL;
  ColorTransform *t = &colorTransform;

  ImGui::SameLine(); ImGui::Text("R"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGCONTRASTANDBRIGHTNESSCHANNELR",&t->channelR)) {t->shouldUpdate = true;} else toolTip("Enables the red input channel");
  ImGui::SameLine(); ImGui::Text("G"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGCONTRASTANDBRIGHTNESSCHANNELG",&t->channelG)) {t->shouldUpdate = true;} else toolTip("Enables the green input channel");
  ImGui::SameLine(); ImGui::Text("B"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGCONTRASTANDBRIGHTNESSCHANNELB",&t->channelB)) {t->shouldUpdate = true;} else toolTip("Enables the blue input channel");
  ImGui::SameLine(); ImGui::Text("|Premul layer"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGCONTRASTANDBRIGHTNESSPREMULCHECK",&t->premul)) {t->shouldUpdate = true;} else toolTip("For usage with the \"Premul\" layer mode (correct transparencies e.g. for brightness)");

  ImGui::PushItemWidth(362);
  ImGui::Text("Contrast");
  v = &t->contrast; if (ImGui::SliderFloat("##DIALOGCONTRASTANDBRIGHTNESSCONTRAST",v,0,2)) {if (*v<0) *v = 0; if (*v>2) *v = 2; t->shouldUpdate = true;} else toolTip("The less contrast the more grey");
  ImGui::Text("Brightness");
  v = &t->brightness; if (ImGui::SliderFloat("##DIALOGCONTRASTANDBRIGHTNESSBRIGHTNESS",v,-1,1)) {if (*v<-1) *v = -1; if (*v>1) *v = 1; t->shouldUpdate = true;} else toolTip("Change the brightness");

  ImGui::Text("Hue");
  v = &t->hue; if (ImGui::SliderFloat("##DIALOGCONTRASTANDBRIGHTNESSVIEWHUE",v,0,360)) {if (*v<0) *v = 0; if (*v>360) *v = 360; t->shouldUpdate = true;} else toolTip("Change the hue of the layer");
  ImGui::Text("Saturation");
  v = &t->saturation; if (ImGui::SliderFloat("##DIALOGCONTRASTANDBRIGHTNESSSATURATION",v,0,2)) {if (*v<0) *v = 0; if (*v>2) *v = 2; t->shouldUpdate = true;} else toolTip("Change the saturation of the layer");
  ImGui::Text("Lightness");
  v = &t->lightness; if (ImGui::SliderFloat("##DIALOGCONTRASTANDBRIGHTNESSLIGHTNESS",v,0,1)) {if (*v<0) *v = 0; if (*v>4) *v = 4; t->shouldUpdate = true;} else toolTip("Change the lightness of the layer");

  ImGui::PopItemWidth();

  ImGui::TextColored(ImVec4(1,0,0,1),"This is destructive, maybe better use Postprocessing");

  if (t->shouldUpdate) {
    t->update();
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) {
      bool hasSelection = l->hasSelection();
      for (int i = 0; i < l->width*l->height; i++) {
        if ((!hasSelection)||(l->pixelStates[i] & PIXELSTATE_SELECTED)) {
          unsigned int col = clone->pixels[i];
          col = t->applyColorTransform(col);
          l->pixels[i] = col;
        }
      }
      repaintLayer(l,true);
    }
  }

  if (ImGui::Button("Apply##DIALOGCONTRASTANDBRIGHTNESSAPPLY")) {
    if (clone != NULL) {delete clone; clone = NULL;}
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
    ImGui::CloseCurrentPopup();
  } else toolTip("Apply brightness and contrast");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGCONTRASTANDBRIGHTNESSCLOSE")) {
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    repaintLayer(l,true);
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't do anything");
  DIALOGEND()
}

void applyColorMatrix(Layer *dest, Layer *source) {
  if (locked(dest,LOCK_ANY)) return;
  if (dest == NULL || source == NULL || dest->width != source->width || dest->height != source->height) return;
  bool hasSelection = dest->hasSelection();
  float *colorMatrix = dest->colorTransform.colorMatrix;
  for (int i = 0; i < dest->width*dest->height; i++) {
    if ((!hasSelection)||(dest->pixelStates[i] & PIXELSTATE_SELECTED)) {
      unsigned int colS = source->pixels[i];
      int rf = colS & 255;
      int gf = (colS>>8) & 255;
      int bf = (colS>>16) & 255;
      int af = (colS>>24) & 255;
      int r = (int)(rf * colorMatrix[0*4+0] + gf * colorMatrix[1*4+0] + bf * colorMatrix[2*4+0] + colorMatrix[4*4+0]);
      int g = (int)(rf * colorMatrix[0*4+1] + gf * colorMatrix[1*4+1] + bf * colorMatrix[2*4+1] + colorMatrix[4*4+1]);
      int b = (int)(rf * colorMatrix[0*4+2] + gf * colorMatrix[1*4+2] + bf * colorMatrix[2*4+2] + colorMatrix[4*4+2]);
      int a = (int)(af * colorMatrix[3*4+3] + colorMatrix[4*4+3]);
      if (r < 0) r = 0;
      if (g < 0) g = 0;
      if (b < 0) b = 0;
      if (a < 0) a = 0;
      if (r > 255) r = 255;
      if (g > 255) g = 255;
      if (b > 255) b = 255;
      if (a > 255) a = 255;
      dest->pixels[i] = r | (g<<8) | (b<<16) | (a<<24);
    }
  }
}

bool colorMatrixDirect = false;
void dialogColorMatrixDirect(bool openIt) {
  colorMatrixDirect = true;
  dialogColorMatrix(openIt);
  colorMatrixDirect = false;
}

void dialogColorMatrix(bool openIt) {
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static float redScale=1, blueScale=1, greenScale=1,allScale=1;
  static bool update = false;
  static float colorMatrixSaved[4*5];
  static bool applyDirect = false;
  static Layer *clone = NULL;

  if (openIt) {
    beforeUndoPoint();
    applyDirect = colorMatrixDirect;
    memcpy(colorMatrixSaved,l->colorTransform.colorMatrix,sizeof(colorMatrixSaved));
    memset(l->colorTransform.colorMatrix,0,sizeof(l->colorTransform.colorMatrix));
    l->colorTransform.colorMatrix[0*4+0] = 1;
    l->colorTransform.colorMatrix[1*4+1] = 1;
    l->colorTransform.colorMatrix[2*4+2] = 1;
    l->colorTransform.colorMatrix[3*4+3] = 1;
    if (applyDirect) {
      if (clone != NULL) {delete clone; clone = NULL;}
      clone = l->clone();
    }
  }

  DIALOGSTART("Color matrix");
  dialogLoadSaveOff = true; dialogLoadSave(false,DIALOG_NONE);

  if (roundButton("Greyscale##DIALOGCOLORMATRIXGREYSCALE", true)) {
    memset(l->colorTransform.colorMatrix,0,sizeof(l->colorTransform.colorMatrix));
    for (int y = 0; y < 3; y++) {
      for (int x = 0; x < 3; x++) {
        l->colorTransform.colorMatrix[x*4+y] = (float)(1.0/3.0);
      }
    }
    l->colorTransform.colorMatrix[3*4+3] = 1;
    update = true;
  }
  if (roundButton("Greyscale with luminance##DIALOGCOLORMATRIXGREYSCALELUMINANCE", true)) {
    memset(l->colorTransform.colorMatrix,0,sizeof(l->colorTransform.colorMatrix));
    for (int y = 0; y < 3; y++) {
      for (int x = 0; x < 3; x++) {
        l->colorTransform.colorMatrix[x*4+y] = luminanceValues[x];
      }
    }
    l->colorTransform.colorMatrix[3*4+3] = 1;
    update = true;
  }

  ImGui::Separator();

  ImGui::PushItemWidth(7*7);

  float *v;
  ImGui::Text("Channel red"); 
  ImGui::SameLine(); ImGui::Text(""); ImGui::SameLine(); if (roundButton("Normalize####DIALOGCOLORMATRIXNORMALIZER",true)) {
    update = true;
    Vector k(l->colorTransform.colorMatrix[0*4+0],l->colorTransform.colorMatrix[0*4+1],l->colorTransform.colorMatrix[0*4+2]);
    k = normalize(k);
    l->colorTransform.colorMatrix[0*4+0] = (float)k.x;
    l->colorTransform.colorMatrix[0*4+1] = (float)k.y;
    l->colorTransform.colorMatrix[0*4+2] = (float)k.z;
  } else toolTip("Final red of red,green,blue should sum up to one");
  v = &l->colorTransform.colorMatrix[0*4+0]; ImGui::Text("Into red"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXRR",v,0,0,4)) {update = true;} else toolTip("Transfer this amount of red into red");
  v = &l->colorTransform.colorMatrix[0*4+1]; ImGui::Text("Into green"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXRG",v,0,0,4)) {update = true;} else toolTip("Transfer this amount of red into green");
  v = &l->colorTransform.colorMatrix[0*4+2]; ImGui::Text("Into blue"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXRB",v,0,0,4)) {update = true;} else toolTip("Transfer this amount of red into blue");
  v = &redScale; ImGui::InputFloat("##DIALOGCOLORSCALEVALUER",v,0,0,4); ImGui::SameLine(); if (roundButton("Scale red by####DIALOGCOLORMATRIXSCALER",true)) {
    update = true;
    l->colorTransform.colorMatrix[0*4+0] *= *v;
    l->colorTransform.colorMatrix[0*4+1] *= *v;
    l->colorTransform.colorMatrix[0*4+2] *= *v;
  } else toolTip("Scale the red values");

  ImGui::Separator();

  ImGui::Text("");
  ImGui::Text("Channel green");
  ImGui::SameLine(); ImGui::Text(""); ImGui::SameLine(); if (roundButton("Normalize####DIALOGCOLORMATRIXNORMALIZEG",true)) {
    update = true;
    update = true;
    Vector k(l->colorTransform.colorMatrix[1*4+0],l->colorTransform.colorMatrix[1*4+1],l->colorTransform.colorMatrix[1*4+2]);
    k = normalize(k);
    l->colorTransform.colorMatrix[1*4+0] = (float)k.x;
    l->colorTransform.colorMatrix[1*4+1] = (float)k.y;
    l->colorTransform.colorMatrix[1*4+2] = (float)k.z;
  } else toolTip("Final green of red,green,blue should sum up to one");
  v = &l->colorTransform.colorMatrix[1*4+0]; ImGui::Text("Into red"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXGR",v,0,0,4)) {update = true;} else toolTip("Transfer this amount of green into red");
  v = &l->colorTransform.colorMatrix[1*4+1]; ImGui::Text("Into green"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXGG",v,0,0,4)) {update = true;} else toolTip("Transfer this amount of green into green");
  v = &l->colorTransform.colorMatrix[1*4+2]; ImGui::Text("Into blue"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXGB",v,0,0,4)) {update = true;} else toolTip("Transfer this amount of green into blue");
  v = &greenScale; ImGui::InputFloat("##DIALOGCOLORSCALEVALUEG",v,0,0,4); ImGui::SameLine(); if (roundButton("Scale green by####DIALOGCOLORMATRIXSCALEG",true)) {
    update = true;
    l->colorTransform.colorMatrix[1*4+0] *= *v;
    l->colorTransform.colorMatrix[1*4+1] *= *v;
    l->colorTransform.colorMatrix[1*4+2] *= *v;
  } else toolTip("Scale the green values");

  ImGui::Separator();

  ImGui::Text("");
  ImGui::Text("Channel blue");
  ImGui::SameLine(); ImGui::Text(""); ImGui::SameLine(); if (roundButton("Normalize####DIALOGCOLORMATRIXNORMALIZEB",true)) {
    update = true;
    update = true;
    Vector k(l->colorTransform.colorMatrix[2*4+0],l->colorTransform.colorMatrix[2*4+1],l->colorTransform.colorMatrix[2*4+2]);
    k = normalize(k);
    l->colorTransform.colorMatrix[2*4+0] = (float)k.x;
    l->colorTransform.colorMatrix[2*4+1] = (float)k.y;
    l->colorTransform.colorMatrix[2*4+2] = (float)k.z;
  } else toolTip("Final blue of red,green,blue should sum up to one");
  v = &l->colorTransform.colorMatrix[2*4+0]; ImGui::Text("Into red"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXBR",v,0,0,4)) {update = true;} else toolTip("Transfer this amount of blue into red");
  v = &l->colorTransform.colorMatrix[2*4+1]; ImGui::Text("Into green"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXBG",v,0,0,4)) {update = true;} else toolTip("Transfer this amount of blue into green");
  v = &l->colorTransform.colorMatrix[2*4+2]; ImGui::Text("Into blue"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXBB",v,0,0,4)) {update = true;} else toolTip("Transfer this amount of blue into blue");
  v = &blueScale; ImGui::InputFloat("##DIALOGCOLORSCALEVALUEB",v,0,0,4); ImGui::SameLine(); if (roundButton("Scale blue by####DIALOGCOLORMATRIXSCALEB",true)) {
    update = true;
    l->colorTransform.colorMatrix[2*4+0] *= *v;
    l->colorTransform.colorMatrix[2*4+1] *= *v;
    l->colorTransform.colorMatrix[2*4+2] *= *v;
  } else toolTip("Scale the blue values");

  ImGui::Separator();
  ImGui::Text("");

  v = &allScale; ImGui::InputFloat("##DIALOGCOLORSCALEVALUEALL",v,0,0,4); ImGui::SameLine(); if (roundButton("Scale all by####DIALOGCOLORMATRIXSCALEALL",true)) {
    update = true;
    l->colorTransform.colorMatrix[0*4+0] *= *v;
    l->colorTransform.colorMatrix[0*4+1] *= *v;
    l->colorTransform.colorMatrix[0*4+2] *= *v;
    l->colorTransform.colorMatrix[1*4+0] *= *v;
    l->colorTransform.colorMatrix[1*4+1] *= *v;
    l->colorTransform.colorMatrix[1*4+2] *= *v;
    l->colorTransform.colorMatrix[2*4+0] *= *v;
    l->colorTransform.colorMatrix[2*4+1] *= *v;
    l->colorTransform.colorMatrix[2*4+2] *= *v;
  } else toolTip("Scale red,green,blue values");

  ImGui::Separator();

  ImGui::Text("");
  ImGui::Text("Channel alpha");
  v = &l->colorTransform.colorMatrix[3*4+3]; ImGui::Text("Scale alpha"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXA",v,0,0,4)) {update = true;} else toolTip("Update alpha by this scaling");

  ImGui::Text("");
  v = &l->colorTransform.colorMatrix[4*4+0]; ImGui::Text("Add to red"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXADDR",v,0,0,2)) {update = true;} else toolTip("Add this amount to red (-256..256)");
  v = &l->colorTransform.colorMatrix[4*4+1]; ImGui::Text("Add to green"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXADDG",v,0,0,2)) {update = true;} else toolTip("Add this amount to green (-256..256)");
  v = &l->colorTransform.colorMatrix[4*4+2]; ImGui::Text("Add to blue"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXADDB",v,0,0,2)) {update = true;} else toolTip("Add this amount to blue (-256..256)");
  v = &l->colorTransform.colorMatrix[4*4+3]; ImGui::Text("Add to alpha"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGCOLORMATRIXADDA",v,0,0,2)) {update = true;} else toolTip("Add this amount to alpha (-256..256)");

  ImGui::PopItemWidth();

  if (roundButton("Save##DIALOGCOLORMATRIXSAVE", true)) {
    dialogLoadSave(true, DIALOG_SAVECOLORMATRIX);
  }
  ImGui::SameLine();
  if (roundButton("Load##DIALOGCOLORMATRIXLOAD", true)) {
    dialogLoadSave(true, DIALOG_LOADCOLORMATRIX);
  }
  ImGui::SameLine();
  if (roundButton("Reset##DIALOGCOLORMATRIXRESET", true)) {
    memset(l->colorTransform.colorMatrix,0,sizeof(l->colorTransform.colorMatrix));
    l->colorTransform.colorMatrix[0*4+0] = 1;
    l->colorTransform.colorMatrix[1*4+1] = 1;
    l->colorTransform.colorMatrix[2*4+2] = 1;
    l->colorTransform.colorMatrix[3*4+3] = 1;
    redScale=1;
    greenScale=1;
    blueScale=1;
    allScale=1;
    update = true;
  }
   
  if (shouldUpdateAll) update = true;
  if (update) {
    update = false;
    if (applyDirect) {
      applyColorMatrix(l,clone); // no update is sent to the layers colorgrading, so the old grading stays and the new grading gets "added" here
    } else {
      l->colorTransform.shouldUpdate = true;
    }
    repaintLayer(l,true);
  }

  if (applyDirect) {
    if (ImGui::Button("Apply##DIALOGCOLORMATRIXAPPLY")) {
      if (clone != NULL) {delete clone; clone = NULL;}
      if (applyDirect) memcpy(l->colorTransform.colorMatrix,colorMatrixSaved,sizeof(colorMatrixSaved));
      shouldUpdateAll = true;
      updatedPixels(l);
      afterUndoPoint();
      ImGui::CloseCurrentPopup();
    } else toolTip("Apply this color transformation. no preview");
    ImGui::SameLine();
  }
  
  if (ImGui::Button("Close##DIALOGCOLORMATRIXCLOSE")) {
    if (applyDirect && clone != NULL) {
      if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
      if (clone != NULL) {delete clone; clone = NULL;}
      memcpy(l->colorTransform.colorMatrix,colorMatrixSaved,sizeof(colorMatrixSaved));
      repaintLayer(l,true);
    }
    ImGui::CloseCurrentPopup();
  } else {if (!applyDirect) toolTip("Apply this color transformation"); else toolTip("Don't do anything");}
  DIALOGEND()
}

void getQuantizedPaletteKMeans(Array<unsigned int> &palette, int colorCount, Layer *l, bool luminance, int steps) {
  Layer *cloned = l->clone();
  Array<unsigned int> colorsWithClusterId;
  int sizeIncrease = 1024*2;
  int currentIndex = 0;
  int currentSize = 0;
  Array<unsigned char> alreadyFound;
  alreadyFound.resize(0x1000000/8); // 256*256*256/8 = 64kb*32 = 2mb
  memset(&alreadyFound[0],0,alreadyFound.size()*sizeof(unsigned char));
  for (int i = 0; i < cloned->width*cloned->height; i++) {
    unsigned int c = cloned->pixels[i];
    int k = c & 0xffffff;
    int pos8 = k / 8;
    int pos7 = k & 7;
    unsigned char b = (unsigned char)(alreadyFound[pos8] & (1<<pos7));
    if (!b) {   
      alreadyFound[pos8] |= (unsigned char)(1<<pos7);
      if (currentIndex+2 >= currentSize) {
        colorsWithClusterId.resize(colorsWithClusterId.size()+sizeIncrease);
        currentSize = (int)colorsWithClusterId.size();
      }
      colorsWithClusterId[currentIndex+0] = c;
      colorsWithClusterId[currentIndex+1] = 0;
      currentIndex += 2;
    }
  }
  colorsWithClusterId.resize(currentIndex);
  if ((int)colorsWithClusterId.size()/2<colorCount) colorCount = (int)colorsWithClusterId.size()/2;
  if (colorCount == 0) return;

#define KMEANSCHANNELS 4
  Array<unsigned int> clusterColorsRGBAW; clusterColorsRGBAW.resize(colorCount*KMEANSCHANNELS);
  srand(0); for (int i2 = 0; i2 < (int)clusterColorsRGBAW.size(); i2++) clusterColorsRGBAW[i2] = (i2/KMEANSCHANNELS)*255/colorCount;

  float sr = luminance ? luminanceValues[0] : 1;
  float sg = luminance ? luminanceValues[1] : 1;
  float sb = luminance ? luminanceValues[2] : 1;

  initStatusBar();
  for (int step = 0; step < steps; step++) {

    for (int i3 = 0; i3 < (int)colorsWithClusterId.size()/2; i3++) {
      unsigned int col = colorsWithClusterId[i3*2+0];
      float r = (float)(col & 255);
      float g = (float)((col>>8) & 255);
      float b = (float)((col>>16) & 255);
      r /= sr;
      g /= sg;
      b /= sb;
      float ld = 256*256*256;
      int cluster = 0;
      for (int i4 = 0; i4 < (int)clusterColorsRGBAW.size()/KMEANSCHANNELS; i4++) {
        float r2 = (float)clusterColorsRGBAW[i4*KMEANSCHANNELS+0];
        float g2 = (float)clusterColorsRGBAW[i4*KMEANSCHANNELS+1];
        float b2 = (float)clusterColorsRGBAW[i4*KMEANSCHANNELS+2];
        r2 /= sr;
        g2 /= sg;
        b2 /= sb;
        float dr = r2 - r;
        float dg = g2 - g;
        float db = b2 - b;
        float d = dr * dr + dg * dg + db * db;
        if (d < ld) {
          ld = d;
          cluster = i4;
        }
      }
      colorsWithClusterId[i3*2+1] = cluster;
    }
  
    for (int i5 = 0; i5 < (int)clusterColorsRGBAW.size(); i5++) clusterColorsRGBAW[i5] = 0;
  
    for (int i6 = 0; i6 < (int)colorsWithClusterId.size()/2; i6++) {
      unsigned int col = colorsWithClusterId[i6*2+0];
      unsigned int c = colorsWithClusterId[i6*2+1];
      int r = col & 255;
      int g = (col>>8) & 255;
      int b = (col>>16) & 255;
      //int a = (col>>24) & 255;
      clusterColorsRGBAW[c*KMEANSCHANNELS+0] += r;
      clusterColorsRGBAW[c*KMEANSCHANNELS+1] += g;
      clusterColorsRGBAW[c*KMEANSCHANNELS+2] += b;
      clusterColorsRGBAW[c*KMEANSCHANNELS+3] += 1;
    }
  
    for (int i7 = 0; i7 < (int)clusterColorsRGBAW.size()/KMEANSCHANNELS; i7++) {
      int w = clusterColorsRGBAW[i7*KMEANSCHANNELS+3];
      if (w != 0) {
        clusterColorsRGBAW[i7*KMEANSCHANNELS+0] /= w;
        clusterColorsRGBAW[i7*KMEANSCHANNELS+1] /= w;
        clusterColorsRGBAW[i7*KMEANSCHANNELS+2] /= w;
      }
    }

    for (int i9 = 0; i9 < (int)clusterColorsRGBAW.size()/KMEANSCHANNELS; i9++) {
      int r0 = clusterColorsRGBAW[i9*KMEANSCHANNELS+0];
      int g0 = clusterColorsRGBAW[i9*KMEANSCHANNELS+1];
      int b0 = clusterColorsRGBAW[i9*KMEANSCHANNELS+2];
      for (int i10 = i9+1; i10 < (int)clusterColorsRGBAW.size()/KMEANSCHANNELS; i10++) {
        int r1 = clusterColorsRGBAW[i10*KMEANSCHANNELS+0];
        int g1 = clusterColorsRGBAW[i10*KMEANSCHANNELS+1];
        int b1 = clusterColorsRGBAW[i10*KMEANSCHANNELS+2];
        if (r1 != r0) continue;
        if (g1 != g0) continue;
        if (b1 != b0) continue;
        clusterColorsRGBAW[i10*KMEANSCHANNELS+0] = rand() & 255;
        clusterColorsRGBAW[i10*KMEANSCHANNELS+1] = rand() & 255;
        clusterColorsRGBAW[i10*KMEANSCHANNELS+2] = rand() & 255;
      }
    }
    updateStatusBar();
  }

  palette.resize(clusterColorsRGBAW.size()/KMEANSCHANNELS);
  for (int i8 = 0; i8 < (int)palette.size(); i8++) {
    int r = clusterColorsRGBAW[i8*KMEANSCHANNELS+0];
    int g = clusterColorsRGBAW[i8*KMEANSCHANNELS+1];
    int b = clusterColorsRGBAW[i8*KMEANSCHANNELS+2];
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    palette[i8] = r|(g<<8)|(b<<16)|0xff000000;
  }

  delete cloned;
}

Array<ImVec4> lastQuantizedPalette;

void dialogQuantizePalette(bool openIt) {
  static Layer *clone = NULL;
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static int colorCount = 0;
  static bool useLuminance = false;
  if (openIt) {
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    colorCount = 256;
    useLuminance = false;
  }
  DIALOGSTART("Quantized palette");

  ImGui::PushItemWidth(64);
  ImGui::Text("Quantization using KMeans (not precise)");
  ImGui::Text("Number of colors"); ImGui::SameLine(); ImGui::InputInt("##DIALOGQUANTIZEPALETTECOLORCOUNT",&colorCount,0,0); toolTip("The color count of the resulting image(1..256)"); if (colorCount < 1) colorCount = 1; if (colorCount > 256) colorCount = 256;
  ImGui::Text("Use luminance"); ImGui::SameLine(); ImGui::Checkbox("##DIALOGQUANTIZEPALETTELUMINANCE",&useLuminance); toolTip("Not just simple greyscale for comparisons");
  ImGui::PopItemWidth();

  if (roundButton("Preview",true) && (!locked(l,LOCK_ANY))) {
    Array<unsigned int> palette;
    getQuantizedPaletteKMeans(palette, colorCount, clone, useLuminance,32);
    if (l->width == clone->width && l->height == clone->height) {
      memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
      l->quantize(palette);
      repaintLayer(l,true);
    }
  } else toolTip("Generate a palette and show a preview in the layer");

  if (ImGui::Button("Save palette##DIALOGQUANTIZEPALETTESAVE")) {
    Array<unsigned int> palette;
    getQuantizedPaletteKMeans(palette, colorCount, clone, useLuminance,32);
    static Array<ImVec4> quantizedPalette;
    quantizedPalette.resize(palette.size());
    for (int i = 0; i < (int)quantizedPalette.size(); i++) {
      quantizedPalette[i] = getImVec4Color(palette[i]);
    }
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    shouldUpdateAll = true;
    ImGui::CloseCurrentPopup();
    sortPalette(quantizedPalette);
    paletteToSave = &quantizedPalette; dialogLoadSave(true,DIALOG_SAVEPALETTE);
  } else toolTip("Generate the palette and save it for later use");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGQUANTIZEPALETTECLOSE")) {
    if ((!locked(l,LOCK_ANY)) && clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    shouldUpdateAll = true;
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't do anything");
  DIALOGEND()
}

void dialogDuplicate(bool openIt) {
  DIALOGSTART("Duplicate layers");

  Array<Layer *> layers;
  bool one = false; for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected) {one = true; layers.push_back(currentCanvas->layers[i]);}
  if (!one) for (int i2 = 0; i2 < (int)currentCanvas->layers.size(); i2++) if (currentCanvas->layers[i2]->state.active) {layers.push_back(currentCanvas->layers[i2]);}

  if (layers.empty()) {
    ImGui::Text("No layers selected or active");
  } else {
    noUndoMessage();
    ImGui::Text("Layers to duplicate");
    ImGui::BeginChild("DUPLICATELAYERSCHILD",ImVec2((float)(main_window_xres/2),(float)(main_window_yres/3)));
    for (int i = 0; i < (int)layers.size(); i++) {
      ImGui::Text("\"%s\"",layers[i]->name);
    }
    ImGui::EndChild();
  }

  if (!layers.empty()) {
    if (ImGui::Button("Duplicate these layers##DIALOGDUPLICATELAYERSDUPLICATE")) {
      currentCanvas->duplicateLayers();
      ImGui::CloseCurrentPopup();
    } else toolTip("Place duplicates of these layers directly above the selected layers");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGDUPLICATELAYERSCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't do anything");
  DIALOGEND()
}

void dialogExtrudeSelection(bool openIt) {
  static Layer *clone = NULL;
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static bool updateIt = false;
  static float angle = 0;
  static float size = 10;
  const float maxLength = 100;
  if (openIt) {
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    memcpy(clone->pixelStates,l->pixelStates,clone->width*clone->height*sizeof(unsigned char)); // pixelStates get not cloned by default
    beforeUndoPoint();
    updateIt = true;
  }
  DIALOGSTART("Extrude selection");

  if (!clone->hasSelection()) {
    ImGui::Text("Nothing selected on this layer.");
  } else {
    ImGui::PushItemWidth(360);
    ImGui::Text("Angle"); ImGui::SameLine(); if (ImGui::SliderFloat("##DIALOGEXTRUDESELECTIONANGLE",&angle,0,360)) {updateIt = true;} else toolTip("A direction in which to expand the selection by"); if (angle<0) angle = 0; if (angle>360) angle = 360;
    ImGui::PopItemWidth();
    ImGui::PushItemWidth(7*8);
    ImGui::Text("Length"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGEXTRUDESELECTIONLENGTH",&size,0,0,0)) {updateIt = true;} else toolTip("The length in pixels of the expansion"); if (size<0) size = 0; if (size>maxLength) size = maxLength;
    ImGui::PopItemWidth();

    if (updateIt) {
      if (!ImGui::IsAnyItemActive()) {
        updateIt = false;
        if (clone->width==l->width&&clone->height==l->height) {
          double sx = sin(-angle*2*PI/360.0);
          double sy = cos(-angle*2*PI/360.0);
          int s = (int)floor(size);
          initStatusBar();
          for (int y = 0; y < l->height; y++) {
            if ((y & 63)==0) updateStatusBar();
            for (int x = 0; x < l->width; x++) {
              bool selected = false;
              for (int i = s-1; i >= 0; i--) {
                int lx = (int)(x + sx * i);
                int ly = (int)(y + sy * i);
                if ((unsigned int)lx < (unsigned int)clone->width && (unsigned int)ly < (unsigned int)clone->height) {
                  unsigned char p = clone->pixelStates[lx+ly*clone->width];
                  selected = p & PIXELSTATE_SELECTED ? true : false;
                  if (selected) break;
                }
              }
              l->pixelStates[x+y*l->width] &= ~PIXELSTATE_SELECTED;
              if (selected) l->pixelStates[x+y*l->width] |= PIXELSTATE_SELECTED;
            }
          }
        }
        repaintLayer(l,true);
      }
    }

  
    if (ImGui::Button("Apply##DIALOGEXTRUDESELECTIONAPPLY")) {
      if (clone != NULL) {delete clone; clone = NULL;}
      ImGui::CloseCurrentPopup();
      shouldUpdateAll = true;
      updatedPixelStates(l);
      afterUndoPoint();
    } else toolTip("Expand the selection");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGEXTRUDESELECTIONCLOSE")) {
    if (clone->width==l->width&&clone->height==l->height) memcpy(l->pixelStates,clone->pixelStates,l->width*l->height*sizeof(unsigned char));
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Don't expand the selection");
  DIALOGEND()
}

enum KEYINGTYPES {
  KEYINGTYPE_SIMPLE = 0,
  KEYINGTYPE_COLOR = 1,
  KEYINGTYPE_COUNT = 2
};
const char *keyingTypeNames[KEYINGTYPE_COUNT] = {"Simple","Color"};

void dialogKeying(bool openIt) {
  static Layer *clone = NULL;
  Layer *l = currentCanvas->getActiveLayer(); if (l == NULL) return;
  static bool updateIt = false;
  static bool binary = false;
  static bool invert = false;
  static int channel = 0;
  static float factor = 0;
  static float factor2 = 0;
  static int type = 0;
  if (openIt) {
    if (clone != NULL) {delete clone; clone = NULL;}
    clone = l->clone();
    beforeUndoPoint();
    updateIt = true;
    channel = 1;
    factor = 4;
    factor2 = 1;
    binary = false;
    invert = false;
    type = KEYINGTYPE_SIMPLE;
  }
  DIALOGSTART("Keying");
  ImGui::PushItemWidth(7*12);
  ImGui::Text("Type");ImGui::SameLine();if (ImGui::Combo("##DIALOGKEYINGTYPE",&type, keyingTypeNames, KEYINGTYPE_COUNT)) {updateIt = true;} else toolTip("The type of keying that should be applied");
  ImGui::PopItemWidth();
  switch(type) {
    case KEYINGTYPE_SIMPLE: {
      ImGui::Text("Simple channel keying");
      ImGui::Text("Red"); ImGui::SameLine(); if (ImGui::RadioButton("##DIALOGKEYINGCHANNEL0", &channel, 0)) {updateIt = true;} else toolTip("Just filter out the red parts");
      ImGui::Text("Green"); ImGui::SameLine(); if (ImGui::RadioButton("##DIALOGKEYINGCHANNEL1", &channel, 1)) {updateIt = true;} else toolTip("Just filter out the green parts");
      ImGui::Text("Blue"); ImGui::SameLine(); if (ImGui::RadioButton("##DIALOGKEYINGCHANNEL2", &channel, 2)) {updateIt = true;} else toolTip("Just filter out the blue parts");
      ImGui::PushItemWidth(300);
      ImGui::Text("Factor"); if (ImGui::SliderFloat("##DIALOGKEYINGFACTOR",&factor,0,8)) {updateIt = true;} else toolTip("Intensity of the keying"); if (factor<0) factor = 0;
      ImGui::PopItemWidth();
    } break;
    case KEYINGTYPE_COLOR: {
      ImGui::Text("Color keying");
      colorItem("","##DIALOGKEYINGCOLOR0",&foregroundColor);
      ImGui::PushItemWidth(300);
      ImGui::Text("Factor"); if (ImGui::SliderFloat("##DIALOGKEYINGFACTOR2",&factor2,0,8)) {updateIt = true;} else toolTip("Intensity of the keying"); if (factor2<0) factor2 = 0;
      ImGui::PopItemWidth();
    } break;
  }
  ImGui::Text("Binary");ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGKEYINGBINARY",&binary)) {updateIt = true;} else toolTip("The keying should only be on/off (alpha = 0 or alpha = 255)");
  ImGui::SameLine();ImGui::Text("Invert");ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGKEYINGINVERT",&invert)) {updateIt = true;} else toolTip("The keying should be inverted (1=0 and 0=1)");

  if (updateIt) {
    if (!ImGui::IsAnyItemActive()) {
      updateIt = false;
      if (clone->width == l->width && clone->height == l->height && (!locked(l,LOCK_ANY))) {
        beforePaintOnAlpha(l);
        switch(type) {
          case KEYINGTYPE_SIMPLE: {filterSimpleKeying(l->pixels,clone->pixels, l->width, l->height, channel, factor, l->pixelStates,l->hasSelection(),l->mode,binary,invert);} break;
          case KEYINGTYPE_COLOR: {filterColorKeying(l->pixels,clone->pixels, l->width, l->height, getUIntColor(foregroundColor), factor2, l->pixelStates,l->hasSelection(),l->mode,binary,invert);} break;
        }
        afterPaintOnAlpha(l);
        repaintLayer(l,true);
      }
    }
  }

  if (ImGui::Button("Apply##DIALOGKEYINGAPPLY")) {
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
    updatedPixels(l);
    afterUndoPoint();
  } else toolTip("Apply the current keying settings to the layer");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGKEYINGCLOSE")) {
    if (clone->width==l->width&&clone->height==l->height) memcpy(l->pixels,clone->pixels,l->width*l->height*sizeof(unsigned int));
    if (clone != NULL) {delete clone; clone = NULL;}
    ImGui::CloseCurrentPopup();
    shouldUpdateAll = true;
  } else toolTip("Don't apply any keying");
  DIALOGEND()
}

void dialogSelectByAlpha(bool openIt) {
  static int alphaThresholdMin = 0;
  static int alphaThresholdMax = 128;
  DIALOGSTART("Select by alpha");
  ImGui::PushItemWidth(64+16*2);
  ImGui::Text("Alpha >= min"); ImGui::SameLine(); ImGui::InputInt("##DIALOGSELECTBYALPHAMIN",&alphaThresholdMin); toolTip("The selection will no be made with alpha values below this");
  ImGui::Text("Alpha <= max"); ImGui::SameLine(); ImGui::InputInt("##DIALOGSELECTBYALPHAMAX",&alphaThresholdMax); toolTip("The selection will no be made with alpha values above this");
  if (alphaThresholdMin<0) alphaThresholdMin = 0;
  if (alphaThresholdMin>255) alphaThresholdMin = 255;
  if (alphaThresholdMax<0) alphaThresholdMax = 0;
  if (alphaThresholdMax>255) alphaThresholdMax = 255;
  ImGui::PopItemWidth();
  if (ImGui::Button("Apply##DIALOGSELECTBYALPHAAPPLY")) {
    beforeUndoPoint();
    currentCanvas->selectByAlpha(alphaThresholdMin,alphaThresholdMax);
    afterUndoPoint();
    ImGui::CloseCurrentPopup();
  } else toolTip("Create a selection with this setting");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGSELECTBYALPHACLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't create a selection here");
  DIALOGEND();
}

void dialogBakeLayers(bool openIt) {
  static int interpolation = INTERPOLATION_NONE;
  DIALOGSTART("Bake layers");
  Array<Layer *> layers;
  bool one = false; for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected) {one = true; layers.push_back(currentCanvas->layers[i]);}
  if (!one) for (int i2 = 0; i2 < (int)currentCanvas->layers.size(); i2++) if (currentCanvas->layers[i2]->state.active) {layers.push_back(currentCanvas->layers[i2]);}

  if (layers.empty()) {
    ImGui::Text("No layers selected or active");
  } else {
    ImGui::Text("You may lose pixel information through baking");
    ImGui::Text("and the layers may be rotated/resized when saving the layers!");
    ImGui::Text("");
    ImGui::Text("Layers to bake");
    ImGui::BeginChild("DIALOGBAKELAYERSCHILD",ImVec2((float)(main_window_xres/2),(float)(main_window_yres/3)));
    for (int i = 0; i < (int)layers.size(); i++) {
      ImGui::Text("\"%s\"",layers[i]->name);
    }
    ImGui::EndChild();
    ImGui::PushItemWidth(7*12);
    ImGui::Text("Interpolation");ImGui::SameLine();ImGui::Combo("##DIALOGBAKELAYERSINTERPOLATION",&interpolation, interpolationNames, INTERPOLATION_COUNT);
  ImGui::SameLine(); ImGui::Text("%s",interpolationDescs[interpolation]);
    ImGui::PopItemWidth();
  }

  if (!layers.empty()) {
    if (ImGui::Button("Bake these layers##DIALOGBAKELAYERSAPPLY")) {
      beforeUndoPoint();
      for (int i = 0; i < (int)layers.size(); i++) {
        Layer *l = layers[i];
        if (l->type == LAYERTYPE_TEXT) {
          l->type = LAYERTYPE_BASIC;
          l->state.lockBits = LOCK_NONE;
        }
        l->bakeLayer(interpolation);
      }
      afterUndoPoint();
      shouldUpdateAll = true;
      ImGui::CloseCurrentPopup();
    } else toolTip("Create new layers without transformations and place it instead of the layers");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGBAKELAYERSCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't bake any layers");
  DIALOGEND()
}

enum IMAGEMEASURES {
  IMAGEMEASURE_PIXELS = 0,
  IMAGEMEASURE_CM = 1,
  IMAGEMEASURE_INCHES = 2,
  IMAGEMEASURE_COUNT = 3
};
const char *imageMeasureNames[IMAGEMEASURE_COUNT] = {"Pixels","Centimeters","Inches"};

void dialogNewImage(bool openIt) {
  static bool keepAspect = true;
  static int w = 1920,h = 1080;
  static int type = IMAGEMEASURE_PIXELS;
  static int dpi = 72;
  static float wcm = 29.7f; static float hcm = 21.0f;
  static float winches = 11; static float hinches = 8.5f;
  static float oneInch = 2.54f;
  static char imageName[PICTURENAMEMAX];
  static double aspectPixels = 1;
  static double aspectCm = 1;
  static double aspectInches = 1;
  if (openIt) {
    static int counter = 0; counter++;
    sprintf(imageName,"New image %d",counter % 1023);
    aspectPixels = h != 0 ? (double)w / h : 1;
    aspectCm = hcm != 0 ? (double)wcm / hcm : 1;
    aspectInches = hinches != 0 ? (double)winches / hinches : 1;
  }
  DIALOGSTART("New picture");
  ImGui::Text("Picture name"); ImGui::SameLine(); DIALOGKEYSHERE(); ImGui::InputText("##DIALOGNEWIMAGENAME",imageName,PICTURENAMEMAX); toolTip("The name of the picture");
  ImGui::PushItemWidth(7*14);
  ImGui::Text("Type"); ImGui::SameLine(); ImGui::Combo("##DIALOGNEWIMAGETYPE",&type, imageMeasureNames, IMAGEMEASURE_COUNT); toolTip("The measure type for the image creation");
  ImGui::SameLine(); if (roundButton("Rotate##DIALOGNEWIMAGEROTATE",true)) {
    float t; int ti;
    ti = w; w = h; h = ti;
    t = wcm; wcm = hcm; hcm = t;
    t = winches; winches = hinches; hinches = t;
  }
  ImGui::PopItemWidth();
  ImGui::PushItemWidth(64+16*2);
  switch(type) {
    case IMAGEMEASURE_PIXELS: {
      ImGui::Text("Picture width"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGNEWIMAGEWIDTH",&w)) {if (keepAspect) h = (int)(w/aspectPixels);} else toolTip("The picture width in pixels");
      ImGui::Text("Picture height"); ImGui::SameLine(); if (ImGui::InputInt("##DIALOGNEWIMAGEHEIGHT",&h)) {if (keepAspect) w = (int)(h*aspectPixels);} else toolTip("The picture height in pixels");
    } break;
    case IMAGEMEASURE_CM: {
      ImGui::Text("Picture dpi"); ImGui::SameLine(); ImGui::InputInt("##DIALOGNEWIMAGEDPI",&dpi); toolTip("The dots per inch (dpi) of the picture");
      ImGui::Text("Picture width in cm"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGNEWIMAGEWIDTHCM",&wcm,0,0,2)) {if (keepAspect) hcm = (float)(wcm/aspectCm);} toolTip("The width of the picture in centimeters");
      ImGui::Text("Picture height in cm"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGNEWIMAGEHEIGHTCM",&hcm,0,0,2)) {if (keepAspect) wcm = (float)(hcm*aspectCm);} toolTip("The height of the picture in centimeters");
      w = (int)(wcm / oneInch * dpi);
      h = (int)(hcm / oneInch * dpi);
      ImGui::Text("Pixels width %d height %d",w,h);
    } break;
    case IMAGEMEASURE_INCHES: {
      ImGui::Text("Picture dpi"); ImGui::SameLine(); ImGui::InputInt("##DIALOGNEWIMAGEDPI",&dpi); toolTip("The dots per inch (dpi) of the picture");
      ImGui::Text("Picture width in inches"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGNEWIMAGEWIDTHINCHES",&winches,0,0,2)) {if (keepAspect) hinches = (float)(winches/aspectInches);} toolTip("The width of the picture in inch");
      ImGui::Text("Picture height in inches"); ImGui::SameLine(); if (ImGui::InputFloat("##DIALOGNEWIMAGEHEIGHTINCHES",&hinches,0,0,2)) {if (keepAspect) winches = (float)(hinches*aspectInches);} toolTip("The height of the picture in inch");
      w = (int)(winches * dpi);
      h = (int)(hinches * dpi);
      ImGui::Text("Pixels width %d height %d",w,h);
    } break;
  }
  ImGui::PopItemWidth();

  ImGui::Text("Preserve proportions");ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGNEWIMAGEKEEPASPECT",&keepAspect)) {
    if (keepAspect) {
      aspectPixels = h != 0 ? (double)w / h : 1;
      aspectCm = hcm != 0 ? (double)wcm / hcm : 1;
      aspectInches = hinches != 0 ? (double)winches / hinches : 1;
    }
  } else toolTip("Keep the images x vs y ratio the same when entering new width or height");

  static int baseMode = 1;
  ImGui::Text("");
  ImGui::BeginChild("DIALOGNEWIMAGECHILD",ImVec2(100,20*4));
  ImGui::Text("Background");
  ImGui::RadioButton("Transparent##DIALOGNEWIMAGERADIO0", &baseMode, 0); toolTip("The background of the new created image should be transparent");
  ImGui::RadioButton("Black##DIALOGNEWIMAGERADIO1", &baseMode, 1); toolTip("The background of the new created image should be black");
  ImGui::RadioButton("White##DIALOGNEWIMAGERADIO2", &baseMode, 2); toolTip("The background of the new created image should be white");
  ImGui::EndChild();
  ImGui::SameLine(); 
  ImVec2 c = ImGui::GetCursorScreenPos();
  if (ImGui::Button("1024x768##DIALOGNEWIMAGE640480")) {type = IMAGEMEASURE_PIXELS; w = 1024; h = 768;}
  ImGui::SameLine(); if (ImGui::Button("800x600##DIALOGNEWIMAGE800600")) {type = IMAGEMEASURE_PIXELS; w = 800; h = 600;}
  ImGui::SameLine(); if (ImGui::Button("640x480##DIALOGNEWIMAGE640480")) {type = IMAGEMEASURE_PIXELS; w = 640; h = 480;}
  ImGui::SameLine(); if (ImGui::Button("320x200##DIALOGNEWIMAGE640480")) {type = IMAGEMEASURE_PIXELS; w = 320; h = 200;}

  c.y += 20; ImGui::SetCursorScreenPos(c);
  if (ImGui::Button("FullHD##DIALOGNEWIMAGEFULLHD")) {type = IMAGEMEASURE_PIXELS; w = 1920; h = 1080;}
  ImGui::SameLine(); if (ImGui::Button("HD##DIALOGNEWIMAGEHD")) {type = IMAGEMEASURE_PIXELS; w = 1280; h = 720;}
  ImGui::SameLine(); if (ImGui::Button("SD(PAL)##DIALOGNEWIMAGESD1")) {type = IMAGEMEASURE_PIXELS; w = 720; h = 576;}
  ImGui::SameLine(); if (ImGui::Button("SD(NTSC)##DIALOGNEWIMAGESD2")) {type = IMAGEMEASURE_PIXELS; w = 720; h = 480;}

  c.y += 20; ImGui::SetCursorScreenPos(c);
  if (ImGui::Button("UHD8K##DIALOGNEWIMAGEUHD8K")) {type = IMAGEMEASURE_PIXELS; w = 7680; h = 4320;}
  ImGui::SameLine(); if (ImGui::Button("UHD4K##DIALOGNEWIMAGEUHD4K")) {type = IMAGEMEASURE_PIXELS; w = 3840; h = 2160;}
  ImGui::SameLine(); if (ImGui::Button("DCI4K##DIALOGNEWIMAGEDCI4K")) {type = IMAGEMEASURE_PIXELS; w = 4096; h = 2160;}

  c.y += 20; ImGui::SetCursorScreenPos(c);
  if (ImGui::Button("A0##DIALOGNEWIMAGEA0")) {type = IMAGEMEASURE_CM; hcm = 84.1f; wcm = 118.9f;}
  ImGui::SameLine(); if (ImGui::Button("A1##DIALOGNEWIMAGEA1")) {type = IMAGEMEASURE_CM; hcm = 59.4f; wcm = 84.1f;}
  ImGui::SameLine(); if (ImGui::Button("A2##DIALOGNEWIMAGEA2")) {type = IMAGEMEASURE_CM; hcm = 42.0f; wcm = 59.4f;}
  ImGui::SameLine(); if (ImGui::Button("A3##DIALOGNEWIMAGEA3")) {type = IMAGEMEASURE_CM; hcm = 29.7f; wcm = 42.0f;}
  ImGui::SameLine(); if (ImGui::Button("A4##DIALOGNEWIMAGEA4")) {type = IMAGEMEASURE_CM; hcm = 21.0f; wcm = 29.7f;}
  ImGui::SameLine(); if (ImGui::Button("A5##DIALOGNEWIMAGEA5")) {type = IMAGEMEASURE_CM; hcm = 14.8f; wcm = 21.0f;}
  ImGui::SameLine(); if (ImGui::Button("A6##DIALOGNEWIMAGEA6")) {type = IMAGEMEASURE_CM; hcm = 10.5f; wcm = 14.8f;}
  ImGui::SameLine(); if (ImGui::Button("A7##DIALOGNEWIMAGEA7")) {type = IMAGEMEASURE_CM; hcm = 7.4f; wcm = 10.5f;}
  ImGui::SameLine(); if (ImGui::Button("A8##DIALOGNEWIMAGEA8")) {type = IMAGEMEASURE_CM; hcm = 5.2f; wcm = 7.4f;}
  ImGui::SameLine(); if (ImGui::Button("A9##DIALOGNEWIMAGEA9")) {type = IMAGEMEASURE_CM; hcm = 3.7f; wcm = 5.2f;}
  ImGui::SameLine(); if (ImGui::Button("A10##DIALOGNEWIMAGEA10")) {type = IMAGEMEASURE_CM; hcm = 2.6f; wcm = 3.7f;}

  c.y += 20; ImGui::SetCursorScreenPos(c);
  if (ImGui::Button("Letter##DIALOGNEWIMAGELETTER")) {type = IMAGEMEASURE_INCHES; hinches = 8.5f; winches = 11.f;}
  ImGui::SameLine(); if (ImGui::Button("Legal##DIALOGNEWIMAGELEGAL")) {type = IMAGEMEASURE_INCHES; hinches = 8.5f; winches = 14.f;}
  ImGui::SameLine(); if (ImGui::Button("Tabloid##DIALOGNEWIMAGETABLOID")) {type = IMAGEMEASURE_INCHES; hinches = 11.f; winches = 17.f;}

  ImGui::Text("");

  if (ImGui::Button("Create##DIALOGNEWIMAGECREATE")) {
    newPicture(w,h,String(imageName));
    Layer *l = currentCanvas->getActiveLayer();
    if (l != NULL) {
      l->selectAll();
      switch(baseMode) {
        case 0: {l->fillSelectionWithColor(0x00000000);} break;
        case 1: {l->fillSelectionWithColor(0xff000000);} break;
        case 2: {l->fillSelectionWithColor(0xffffffff);} break;
      }
      l->selectNone();
    }
    ImGui::CloseCurrentPopup();
  } else toolTip("Create a new picture");
  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGNEWIMAGECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't create a new picture");
  DIALOGEND()
}

void dialogGetLayersFromPicture(bool openIt) {
  static int selected = -1;
  if (openIt) {
    selected = -1;
  }
  DIALOGSTART("Get selected layers from other picture");
  if ((int)canvas.size()>1) {
    ImGui::Text("Insert layers from this picture");
  } else {
    ImGui::Text("No other picture available.");
  }
  ImGui::BeginChild("CHILDDIALOGGETLAYERSFROMPICTURE",ImVec2((float)(main_window_xres/2),(float)(main_window_yres/3)));
  for (int i = 0; i < (int)canvas.size(); i++) {
    if (canvas[i] != currentCanvas) {
      int count = 0;
      for (int i2 = 0; i2 < (int)canvas[i]->layers.size(); i2++) {
        if (canvas[i]->layers[i2]->state.selected||canvas[i]->layers[i2]->state.active) {
          count++;
        }
      }
  
      if (ImGui::Button(combined(String(selected == i ? ">" : " ")+String("\"")+String(canvas[i]->pictureName) + String("\"  selected layers:") + String::fromInt(count) + String("##DIALOGGETLAYERSFROMPICTURELINE")).c_str())) {
        selected = i;
      }
    }
  }
  ImGui::EndChild();

  if (selected >= 0 && selected < (int)canvas.size()) {
    if (ImGui::Button("Get layers##DIALOGGETLAYERSFROMPICTUREGETLAYERS")) {
      int pos = 0;
      for (int i = 0; i < (int)currentCanvas->layers.size(); i++) {
        if (currentCanvas->layers[i]->state.selected||currentCanvas->layers[i]->state.active) {
          pos = i;
          break;
        }
      }
      Canvas *otherCanvas = canvas[selected];
      for (int i2 = 0; i2 < (int)otherCanvas->layers.size(); i2++) {
        Layer *l = otherCanvas->layers[i2];
        if (l->state.active || l->state.selected) {
          Layer *l2 = l->clone();
          currentCanvas->insertLayer(l2,pos); pos++;
        }
      }
      shouldUpdateAll = true;
      ImGui::CloseCurrentPopup();
    } else toolTip("Get the layers from the other picture and place them above the current selection");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGGETLAYERSFROMPICTURECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't get any layers");
  DIALOGEND()
}

void dialogUpdateLayer(bool openIt) {
  static int expandLeft = 0, expandRight = 0, expandTop = 0, expandBottom = 0;
  static double x0=0,y0=0,x1=0,y1=0;
  Layer *l = currentCanvas->getActiveLayer();

  if (openIt) {
    if (l != NULL) {
      x0 = 0;
      y0 = 0;
      x1 = l->width;
      y1 = l->height;
    }
  }

  DIALOGSTART("Update layer");
  if (l != NULL) {
    ImGui::Text("Layer type:%s", layerTypeNames[l->type]);
    switch(l->type) {
      case LAYERTYPE_TILEMAP: {
        Layer *t = currentCanvas->getLayerById(l->tileSourceLayerId);
        if (t == NULL) ImGui::Text("This layers tileset was deleted"); else ImGui::Text("Has tileset: \"%s\"",t->name);
      } break;
    }
    if (l->sourceLayerId != 0) {Layer *r = currentCanvas->getLayerById(l->sourceLayerId); if (r == NULL) ImGui::Text("This layers source/reference data was deleted"); else ImGui::Text("Displays as a reference of layer: \"%s\"",r->name);}
    ImGui::Text("");
    ImGui::Text("Old layer pixel data width %d\n", l->width);
    ImGui::Text("Old layer pixel data height %d\n", l->height);
    ImGui::Text("");
    int newWidth = l->width + expandLeft + expandRight;
    int newHeight = l->height + expandTop + expandBottom;
    if (newWidth < 1) {newWidth = 1; expandLeft = 0; expandRight = -l->width+1;}
    if (newHeight < 1) {newHeight = 1; expandTop = 0; expandBottom = -l->height+1;}
    ImGui::Text("New layer pixel data width %d\n", newWidth);
    ImGui::Text("New layer pixel data height %d\n", newHeight);
    ImGui::Text("");
    ImGui::Separator();
    int layerX0 = -expandLeft; int layerX1 = l->width + expandRight;
    int layerY0 = -expandTop; int layerY1 = l->height + expandBottom;
    int k;
    ImGui::PushItemWidth(64+16*2);
    k = (int)(layerX1-layerX0);ImGui::Text("Layer width");ImGui::SameLine();if (ImGui::InputInt("##DIALOGUPDATELAYERLAYERWIDTH",&k)) {layerX1 = layerX0 + k;} else toolTip("The width of the layer in pixels");
    k = (int)(layerY1-layerY0);ImGui::Text("Layer height");ImGui::SameLine();if (ImGui::InputInt("##DIALOGUPDATELAYERLAYERHEIGHT",&k)) {layerY1 = layerY0 + k;} else toolTip("The height of the layer in pixels");
    k = (int)(layerX0);ImGui::Text("Layer x");ImGui::SameLine();if (ImGui::InputInt("##DIALOGUPDATELAYERLAYERX",&k)) {int v = layerX1-layerX0;layerX0 = k;layerX1 = layerX0+v;} else toolTip("The x position of the layer in pixels");
    k = (int)(layerY0);ImGui::Text("Layer y");ImGui::SameLine();if (ImGui::InputInt("##DIALOGUPDATELAYERLAYERY",&k)) {int v = layerY1-layerY0;layerY0 = k;layerY1 = layerY0+v;} else toolTip("The y position of the layer in pixels");
    ImGui::PopItemWidth();
    double w = layerX1-layerX0;
    double h = layerY1-layerY0;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (ImGui::Button("tl##DIALOGUPDATELAYERTL")) {layerX0 = (int)x0;layerY0 = (int)y0;} else toolTip("Layer is at the upper left of the current layer");
    ImGui::SameLine();
    if (ImGui::Button("tc##DIALOGUPDATELAYERTC")) {layerX0 = (int)((x0+x1)/2-w/2);layerY0 = (int)y0;} else toolTip("Layer is at the upper center of the current layer");
    ImGui::SameLine();
    if (ImGui::Button("tr##DIALOGUPDATELAYERTR")) {layerX0 = (int)(x1-w);layerY0 = (int)(y0);} else toolTip("Layer is at the upper right of the current layer");
  
    if (ImGui::Button("cl##DIALOGUPDATELAYERCL")) {layerX0 = (int)(x0);layerY0 = (int)((y0+y1)/2-h/2);} else toolTip("Layer is at the mid left of the current layer");
    ImGui::SameLine();
    if (ImGui::Button("cc##DIALOGUPDATELAYERCC")) {layerX0 = (int)((x0+x1)/2-w/2);layerY0 = (int)((y0+y1)/2-h/2);} else toolTip("Layer is at the center of the current layer");
    ImGui::SameLine();
    if (ImGui::Button("cr##DIALOGUPDATELAYERCR")) {layerX0 = (int)(x1-w);layerY0 = (int)((y0+y1)/2-h/2);} else toolTip("Layer is at the mid right of the current layer");
  
    if (ImGui::Button("bl##DIALOGUPDATELAYERBL")) {layerX0 = (int)x0;layerY0 = (int)(y1-h);} else toolTip("Layer is at the bottom left of the current layer");
    ImGui::SameLine();
    if (ImGui::Button("bc##DIALOGUPDATELAYERBC")) {layerX0 = (int)((x0+x1)/2-w/2);layerY0 = (int)(y1-h);} else toolTip("Layer is at the bottom center of the current layer");
    ImGui::SameLine();
    if (ImGui::Button("br##DIALOGUPDATELAYERBR")) {layerX0 = (int)(x1-w);layerY0 = (int)(y1-h);} else toolTip("Layer is at the bottom right of the current layer");
  
    layerX1 = (int)(layerX0+w);
    layerY1 = (int)(layerY0+h);
    expandLeft = -layerX0; expandRight = layerX1 - l->width;
    expandTop = -layerY0; expandBottom = layerY1 - l->height;
    ImGui::Separator();
    ImGui::Text("");

    ImGui::PushItemWidth(64+16*2);
    ImGui::Text("Expand left"); ImGui::SameLine(); ImGui::InputInt("##DIALOGUPDATELAYEREXPANDLEFT",&expandLeft); toolTip("Expand the layer by this pixel count on the left");
    ImGui::Text("Expand top"); ImGui::SameLine(); ImGui::InputInt("##DIALOGUPDATELAYEREXPANDTOP",&expandTop); toolTip("Expand the layer by this pixel count on the top");
    ImGui::Text("Expand right"); ImGui::SameLine(); ImGui::InputInt("##DIALOGUPDATELAYEREXPANDRIGHT",&expandRight); toolTip("Expand the layer by this pixel count on the right");
    ImGui::Text("Expand bottom"); ImGui::SameLine(); ImGui::InputInt("##DIALOGUPDATELAYEREXPANDBOTTOM",&expandBottom); toolTip("Expand the layer by this pixel count on the bottom");
    ImGui::PopItemWidth();
    ImGui::Text("");
    if (ImGui::Button("Apply##DIALOGUPDATELAYERAPPLY")) {
      beforeUndoPoint();
      l->enlargenLayerBy(expandLeft,expandTop,expandRight,expandBottom);
      afterUndoPoint();
      ImGui::CloseCurrentPopup();
    } else toolTip("Update the layer");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGUPDATELAYERCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't update the layer");
  DIALOGEND()
}

void exportLayersRawDialogOpen(const char *shortPath, const char *longFileName) {
  dialogShortPath = String(shortPath);
  dialogLongFileName = String(longFileName);
  dialogExportLayersRaw(true);
}

typedef void (*LOADSAVEFUNC)(const char *shortPath, const char *longFileName);
const char *imgs = ".png,.jpg,.tga,.bmp,.psd,.gif,.pic,.pnm,.hdr,.svg,.pcx,.lbm";
const char *png = ".png";
const char *psd = ".psd";
const char *all = "*.*";
const char *pal = "*.pa2";
const char *grad = "*.gr2";
const char *brush = "*.br2";
const char *svg = "*.svg";
const char *img = "*.wyp";
const char *fnt = "*.ttf";
const char *tilemap = "*.tm2";
const char *gradientCrv = "*.cr2";
const char *colorMatrix = "*.cm2";
const char *txt = "*.txt";
const char *lut = "*.cube";
const char *tga = "*.tga";
const char *cmapped = ".tga,.pcx,.lbm";
const char *calib = "*.cl2";
const char *settings = "*.wps";
const char *dialogCaption[DIALOG_COUNT] = {"NO MODE","Import image","Insert image layer(s)","Export layer(s)","Export png","Load palette","Save palette","Export layer(s) raw","Insert psd","Load gradient","Save gradient","Insert svg","Load brush shape svg","Load brush","Save brush","Load brushes","Save brushes","Load image","Save image", "Add font", "Save font","Load gradient curves","Save gradient curves","Load tiling anim","Save tiling anim","Load tilemap","Save tilemap","Select gallery folder","Import folder into single layer","Load color matrix","Save color matrix","Load histogram","Color transfer","Load histogram per channel","Save text","Copy/paste text","Load UTF8 text","LUT Color lookup","Export (paletted) tga","Palette from (paletted) picture", "Load calibration", "Save calibration", "Save wyp image as new version","File information","Find file","Edit text file","Load settings","Save settings"};
const char *proceedButton[DIALOG_COUNT] = {"<button>", "Load","Load","Save","Save","Load","Save","Save","Load","Load","Save","Load","Load","Load","Save","Load","Save","Load","Save","Load","Save","Load","Save","Load","Save","Load","Save","Select","Select","Load","Save","Load","Load","Load","Save","Load","Load","Load","Save","Load","Load","Save","Save","Show","Find","Edit","Load","Save"};
const char *dialogFileTypes[DIALOG_COUNT] = {"",imgs,imgs,png,png,pal,pal,png,psd,grad,grad,svg,svg,brush,brush,brush,brush,img,img,fnt,fnt,gradientCrv,gradientCrv,png,png,tilemap,tilemap,"","",colorMatrix,colorMatrix,imgs,imgs,imgs,txt,txt,txt,lut,tga,cmapped,calib,calib,img,all,all,txt,settings,settings};
const char *dialogDefaultExtension[DIALOG_COUNT] = {"","","",".png",".png",".pa2",".pa2",".png",".psd",".gr2",".gr2",".svg",".svg",".br2",".br2",".br2",".br2",".wyp",".wyp",".ttf",".ttf",".cr2",".cr2",".png",".png",".tm2",".tm2","","",".cm2",".cm2",".png",".png",".png",".txt",".txt",".txt",".cube",".tga",".tga",".cl2",".cl2",".wyp","","",".txt",".wps",".wps"};
LOADSAVEFUNC funcs[DIALOG_COUNT] = {NULL, importImage,insertImageLayers,exportLayers,exportPNG,loadPalette,savePalette,exportLayersRawDialogOpen,insertPSD,loadGradient,saveGradient,insertSVG,loadBrushShape,loadBrush,saveBrush,loadBrushes,saveBrushes,loadImage,saveImage,loadFont,saveFont,loadGradientCurve,saveGradientCurve,loadTilingAnim,saveTilingAnim,loadTileMap,saveTileMap,selectGalleryFolder,importFolder,loadColorMatrix,saveColorMatrix,histogramMatch,colorTransfer,histogramMatchingColored,saveText,loadText,loadTextUTF8,loadLUT,exportTGA,paletteFromPicture,loadCalibration,saveCalibration,saveImage,fileInfo,findFile,editTextFile,loadSettings,saveSettings};

static char _lower(char v) {
  if (v>='A'&&v<='Z') return (char)(v-'A'+'a');
  return v;
}

static bool caseInsensitiveLesser(const String &a, const String &b) {
  int32_t l = a.length();
  if (b.length()<l) l = b.length();
  for (int32_t i = 0; i < l; i++) {
    if (_lower(b[i])==_lower(a[i])) continue;
    return _lower(b[i])<_lower(a[i]);
  }
  return b.length()<a.length();
}

void sortFileNames(Array<File> &files, int column, bool sortOrder) {
  for (int i = 0; i < (int)files.size(); i++) {
    for (int j = i+1; j < (int)files.size(); j++) {
      bool bigger = false;
      String nameHere = (files[i].name.name + files[i].name.extension);
      bool dirHere = files[i].attributes & DOS_ATTR_SUBDIR;
      bool dirThere = files[j].attributes & DOS_ATTR_SUBDIR;
      switch(dirHere?0:column) {
      case 0: bigger = caseInsensitiveLesser(nameHere, (files[j].name.name + files[j].name.extension)); break;
      case 1: bigger = caseInsensitiveLesser((files[i].name.extension + files[i].name.name), (files[j].name.extension + files[j].name.name)); break;
      case 2: bigger = files[i].size < files[j].size; break;
      case 3: bigger = files[i].date < files[j].date; break;
      }
      if ((!dirHere)&&sortOrder) bigger = !bigger;
      if (dirHere != dirThere) {
        if (dirHere) bigger = false; else bigger = true;
      }
      if (bigger) {
        File t = files[i];
        files[i] = files[j];
        files[j] = t;
      }
    }
  }
}

unsigned int dialogLoadSaveGameObjectUniqueId = 0;
String dialogLoadSaveSetFileNameAndPath="";
int dialogLoadSaveModeId = 0;

LOADSAVEFUNC loadSaveFunc = NULL; 
String loadSaveShortPath; 
String loadSaveLongFileName;

void callLoadSaveFunc() {
  if (loadSaveFunc == NULL) {dialogLoadSaveModeId = 0;return;}
  loadSaveFunc(loadSaveShortPath.c_str(), loadSaveLongFileName.c_str());
  dialogLoadSaveModeId = 0;
}

bool dialogOverwriteDone = false;

void dialogOverwrite(bool openIt) {
  if (openIt) {
    dialogOverwriteDone = false;
    String shortPath = shortFileName(loadSaveShortPath+loadSaveLongFileName);
    FILE *in = fopen(dosFileName(shortPath).c_str(),"rb");
    if (in == NULL) {
      dialogOverwriteDone = true;
      callLoadSaveFunc();
      return;  // don't open dialog
    }
    fclose(in);
  }
  DIALOGSTART("Overwrite file")
  ImGui::Text("Overwrite old file?");
  ImGui::BeginChild("##DIALOGOVERWRITECHILD",ImVec2((float)(main_window_xres/2),64));
  ImGui::TextWrapped("Filename:%s",loadSaveLongFileName.c_str());
  ImGui::TextWrapped("Path:%s",loadSaveShortPath.c_str());
  ImGui::EndChild();
  ImGui::Separator();
  if (ImGui::Button("Overwrite##DIALOGOVERWRITEOVERWRITE")) {
    callLoadSaveFunc();
    dialogOverwriteDone = true;
    dialogLoadSaveModeId = 0;
    ImGui::CloseCurrentPopup();
  }
  ImGui::SameLine();
  if (ImGui::Button("Don't##DIALOGOVERWRITECLOSE")) {
    dialogLoadSaveModeId = 0;
    ImGui::CloseCurrentPopup();
  }
  DIALOGEND()
}

bool fileSystemUpdatedHere = false;
void dialogCreateFolder(bool openIt) {
  static char folderName[MAX_LFN_PATH];
  if (openIt) {
    sprintf(folderName,"%s","");
  }
  DIALOGSTART("Create a new folder")
  ImGui::BeginChild("##DIALOGCREATEFOLDERCHILD",ImVec2((float)(main_window_xres/2),64));
  String k = String(folderName);
  String f = loadSaveShortPath + k + String(k.empty() ? "" : "/");
  ImGui::TextWrapped("Short path:%s",shortFileName(f).c_str()); toolTip("The short DOS path");
  ImGui::Separator();
  ImGui::TextWrapped("Long path:%s",longFileName(f).c_str()); toolTip("The long (doslfn.com) DOS path");
  ImGui::EndChild();
  ImGui::Separator();
  ImGui::Text("Folder name"); ImGui::SameLine(); DIALOGKEYSHERE(); ImGui::InputText("##DIALOGCREATEFOLDERFOLDERNAME",folderName,MAX_LFN_PATH); toolTip("How the new folder to create should be named here");
  ImGui::Separator();
  if (!k.empty()) {
    if (ImGui::Button("Create folder##DIALOGCREATEFOLDERCREATE")) {
      String f = loadSaveShortPath + k;
      if (!doslfnCreateDirectory(f.c_str())) {
        dosCreateFolder(f);
      }
      fileSystemUpdatedHere = true;
      ImGui::CloseCurrentPopup();
    } else toolTip("Create this folder");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGCREATEFOLDERCLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't create any new folder");
  DIALOGEND()
}

void dialogRenameFile(bool openIt) {
  static char renameName[MAX_LFN_PATH];
  static bool alreadyExists = false;
  static bool testForExist = false;
  if (openIt) {
    sprintf(renameName,"%s",loadSaveLongFileName.c_str());
    testForExist = true;
  }
  DIALOGSTART("Rename a file")
  ImGui::BeginChild("##DIALOGRENAMEFILECHILD",ImVec2((float)(main_window_xres/2),64));
  String k = String(renameName);
  String f = loadSaveShortPath + k;
  ImGui::TextWrapped("Short path:%s",shortFileName(f).c_str()); toolTip("The short DOS path");
  ImGui::Separator();
  ImGui::TextWrapped("Long path:%s",longFileName(f).c_str()); toolTip("The long (doslfn.com) DOS path");
  ImGui::EndChild();
  ImGui::Separator();
  ImGui::Text("Rename file to"); ImGui::SameLine(); DIALOGKEYSHERE(); if (ImGui::InputText("##DIALOGRENAMEFILEFILENAME", renameName, MAX_LFN_PATH)) {testForExist = true;} else toolTip("The new name of this file");
  if (testForExist) {
    String k2 = String(renameName);
    String f2 = loadSaveShortPath + k2;
    testForExist = false;
    alreadyExists = false;
    FILE *in = fopen(dosFileName(shortFileName(dosFileName(f2))).c_str(),"rb");
    if (in != NULL) {
      alreadyExists = true;
      fclose(in);
    }
  }
  if (alreadyExists) {ImGui::TextColored(ImVec4(1,0,0,1),"Filename already used");}
  ImGui::Separator();
  if (!k.empty() && (!alreadyExists)) {
    if (ImGui::Button("Rename file##DIALOGRENAMEFILECREATE")) {
      String k2 = String(renameName);
      String f0 = loadSaveShortPath + loadSaveLongFileName;
      String f2 = loadSaveShortPath + k2;
      if (!doslfnRename(f0.c_str(), f2.c_str())) {
        rename(f0.c_str(), f2.c_str());
      }
      fileSystemUpdatedHere = true;
      ImGui::CloseCurrentPopup();
    } else toolTip("Rename the file");
    ImGui::SameLine();
  }
  if (ImGui::Button("Close##DIALOGRENAMEFILECLOSE")) {
    ImGui::CloseCurrentPopup();
  } else toolTip("Don't create rename the file");
  DIALOGEND()
}

void resize2(String &s, int len) {
  int a = s.length();
  s.resize(len);
  memset(&s[a],0,len-a);
}

String lastPath = "";

#define TOOLTIP(__a__) {if (!previewOn) toolTip(__a__);}

extern String lastUsedImageFileName;

void dialogLoadSave(bool openIt, int dialogMode) {

  static int mode = DIALOG_NONE; if (dialogMode != DIALOG_NONE) mode = dialogMode;
#define FILTERNAMEMAX 16
  static char filter[FILTERNAMEMAX];


  static bool previewOn = false; 
  static bool driveReady = true;
  static bool needsRescanFiles = false;
  static bool longFileNames = false;
  static bool initColumns = false;
  static Array<char> driveLetters;
  static Array<File> files;
  static int sortByColumn = 0;
  static bool sortingOrder[4] = {false};
  static String paths[DIALOG_COUNT];
  static String fileNames[DIALOG_COUNT];
  static String path2 = "";
  static String scrollToFileName;
  static String returnToPath;
  static int scrollToHelper = 0;
  const int NAMEMAXHERE = 513;
  if (openIt) {
    if (!reOpen) {
      initColumns = true;
      previewOn = false;
      memset(filter,0,sizeof(filter));
      needsRescanFiles = true;
      driveLetters.clear();
      for (int i = 'A'; i <= 'Z'; i++) {
        if (dosHasDrive((char)i)) driveLetters.push_back((char)i);
      }
      for (int j = 0; j < DIALOG_COUNT; j++) {
        fileNames[j] = ""; // little bug
        resize2(fileNames[j],NAMEMAXHERE);
      }
      scrollToHelper=0;
      if (!dialogLoadSaveSetFileNameAndPath.empty()) {
        String zwo = dialogLoadSaveSetFileNameAndPath;
        dialogLoadSaveSetFileNameAndPath = unixFileName(SHORTFILENAME(zwo));
        fileNames[mode] = getName(zwo) + getExtension(zwo);
        scrollToFileName = toLower(fileNames[mode]);
        scrollToHelper = 2;
        resize2(fileNames[mode],NAMEMAXHERE);
        paths[mode] = getPath(dialogLoadSaveSetFileNameAndPath);
        dialogLoadSaveSetFileNameAndPath = "";
      }
      switch(mode) {
        case DIALOG_SAVEIMAGEASNEWVERSION: {
          String path = getPath(lastUsedImageFileName);
          paths[mode] = path;
          String name = getName(lastUsedImageFileName);
          String ext = ".WYP";
          bool found = false;
          for (int i = 0; i < 100; i++) {
            sprintf(&ext[0],".W%02d",i);
            FILE *in = fopen(dosFileName(shortFileName(dosFileName(path+name+ext))).c_str(),"rb");
            if (in != NULL) {
              fclose(in);
            } else {
              found = true;
              break;
            }
          }
          if (found) {
            fileNames[mode] = name + ext;
          }
        } break;
      }
    }
    reOpen = false;
  }
  DIALOGSTART(dialogCaption[mode])
  ImGui::PushStyleColor(ImGuiCol_ModalWindowDarkening,ImVec4(0,0,0,0.5)); dialogOverwrite(false); ImGui::PopStyleColor();
  ImGui::PushStyleColor(ImGuiCol_ModalWindowDarkening,ImVec4(0,0,0,0.5)); dialogCreateFolder(false); ImGui::PopStyleColor(); if (fileSystemUpdatedHere) {fileSystemUpdatedHere = false;needsRescanFiles=true;}
  ImGui::PushStyleColor(ImGuiCol_ModalWindowDarkening,ImVec4(0,0,0,0.5)); dialogRenameFile(false); ImGui::PopStyleColor(); if (fileSystemUpdatedHere) {fileSystemUpdatedHere = false;needsRescanFiles=true;}

  noUndoMessage();
  if (paths[mode].empty()) {paths[mode] = getCWD();}
  if (needsRescanFiles) {
    clearPreview();
    needsRescanFiles = false;
    files.clear();
    char driveLetter = paths[mode][0];
    driveReady = true;
    if (driveLetter>='A'&&driveLetter<='B') {driveReady = dosIsDriveReady(driveLetter);}
    if (driveReady) {
      files = dosGetFiles(paths[mode]);
    }
    for (int i = 0; i < (int)files.size(); i++) {
      if (files[i].name.name == "." || files[i].name.name == "..") {files.erase(i,1);i--;} else
      if ((files[i].attributes & 0x1f) != DOS_ATTR_SUBDIR && (files[i].attributes & 0x1f) != DOS_ATTR_NORMAL) {files.erase(i,1);i--;}
    }
    if (longFileNames) {
      for (int i = 0; i < (int)files.size(); i++) {
          files[i].name.full = LONGFILENAME(files[i].name.full);
          files[i].name.name = getName(files[i].name.full);
          files[i].name.extension = getExtension(files[i].name.full);
      }
    }
    sortFileNames(files, sortByColumn, sortingOrder[sortByColumn]);
    path2 = LONGFILENAME(paths[mode]);
  }
#if !defined(__DJGPP__)
  ImGui::Text("Long filenames"); TOOLTIP("Use long filenames (provided by e.g. doslfn.com)"); ImGui::SameLine(); if(ImGui::Checkbox("##DIALOGLOADSAVELONGFILENAMES", &longFileNames)) needsRescanFiles = true;
#endif
  ImGui::SameLine();
  for (int i = 0; i < (int)driveLetters.size(); i++) {
    if (i != 0) ImGui::SameLine();
    char a = driveLetters[i];
    if (ImGui::Button((String::fromChar(a)+":##DIALOGLOADSAVEDRIVELETTER"+toString(i)).c_str())) {
      paths[mode] = String::fromChar(a) + ":/";
      needsRescanFiles = true;
      //log_setBiosCursor(0,0);
    } else TOOLTIP("Select this drive letter");
  }
  ImGui::Text("%s",dialogFileTypes[mode]); TOOLTIP("The default filetypes for this");
  ImGui::Separator();
  SVG *svg = &svgs["search"];ImGui::Image((ImTextureID)svg->glHandle,ImVec2((float)svg->w,(float)svg->h));ImGui::SameLine();ImGui::InputText("##DIALOGLOADSAVEFILTER",filter,FILTERNAMEMAX); TOOLTIP("You only see files with this in their name");
  ImGui::SameLine();
  if (ImGui::Button("Create folder##DIALOGLOADSAVECREATEFOLDER")) {
      loadSaveShortPath = paths[mode]; 
      dialogCreateFolder(true);
  } else TOOLTIP("Create a new folder here");
  ImGui::SameLine();
  if (ImGui::Button("Rename file##DIALOGLOADSAVERENAMEFILE")) {
      loadSaveShortPath = paths[mode]; 
      loadSaveLongFileName = fileNames[mode];
      loadSaveLongFileName.resize((int)strlen(loadSaveLongFileName.c_str()));
      if (!loadSaveLongFileName.empty()) dialogRenameFile(true);
  } else TOOLTIP("Create a new folder here");
  ImGui::SameLine();
  ImGui::Text("Preview"); ImGui::SameLine(); if (ImGui::Checkbox("##DIALOGLOADSAVEPREVIEW",&previewOn)) {if (previewOn) clearPreview();} else TOOLTIP("Show a tiny preview of this in a box");
  if (previewOn && previewAspect != 0) {
    ImGui::BeginTooltip();
    ImGui::Image((ImTextureID)previewTexture,ImVec2((float)previewWidth,(float)(previewHeight*aspectRatio*main_window_yres/main_window_xres/previewAspect)));
    ImGui::EndTooltip();
  }
  ImGui::Separator();
  if (ImGui::Button("Home##DIALOGLOADSAVEHOME")) {
    paths[mode] = appFolder;
    needsRescanFiles=true;
  } else TOOLTIP("Navigate to the folder where you started the program");
  ImGui::SameLine();
  if (ImGui::Button("Last##DIALOGLOADSAVELASTPATH")) {
    paths[mode] = lastPath;
    needsRescanFiles=true;
  } else TOOLTIP("Navigate to the folder you used before");
  ImGui::SameLine();

  ImGui::SameLine();
  ImGui::Text("%s",path2.c_str()); TOOLTIP("The current path"); // Text Wrapped has no window Size here
  ImGui::Separator();
  bool setScrollY0 = false;
  if (paths[mode].length() > 3 && ImGui::Button("..##DIALOGLOADSAVEPATHBACK")) {
    int k = paths[mode].substr(0,paths[mode].length()-1).findLast("/");
    if (k>=0) paths[mode] = paths[mode].substr(0,k+1);
    needsRescanFiles = true;
    setScrollY0 = true;
  } else TOOLTIP("Navigate one folder up");
  ImGui::SameLine(); ImGui::Text("Sort by:"); TOOLTIP("Sort the files by this property"); ImGui::SameLine();
  for (int l = 0; l < 4; l++) {
    if (l!=0) ImGui::SameLine();
    static const char *headerButtonNames[4] = {"Filename##DIALOGLOADSAVEFILENAMES","Ext##DIALOGLOADSAVEEXTS","Size##DIALOGLOADSAVESIZES","Date##DIALOGLOADSAVEDATES"};
    if (ImGui::Button(headerButtonNames[l])) {
      sortByColumn = l;
      sortingOrder[l] = !sortingOrder[l];
      needsRescanFiles = true;
    } else TOOLTIP("Click on this to sort up or down");
  }
  ImGui::Separator();
  int w = main_window_xres/2;
  int h = main_window_yres/2;
  if (!driveReady) {
    if (ImGui::Button("Drive not ready.. Retry.##DIALOGLOADSAVERETRY")) {
      needsRescanFiles = true;
    } else TOOLTIP("Click this to try again");
  } else {
    ImGui::BeginChild("DIALOGLOADSAVECHILD",ImVec2((float)w,(float)h));
    if (setScrollY0) {setScrollY0 = false; ImGui::SetScrollY(0);}
    ImGui::Columns(4);
    String filter2 = toLower(filter);  
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(1,0));  
    for (int j = 0; j < 4; j++) {
      if (initColumns) {
          if (j == 1) ImGui::SetColumnOffset(j,ImGui::GetColumnOffset(j-1)+7*20);
          if (j == 2) ImGui::SetColumnOffset(j,ImGui::GetColumnOffset(j-1)+7*5);
          if (j == 3) ImGui::SetColumnOffset(j,ImGui::GetColumnOffset(j-1)+7*10);
      }
      for (int i = 0; i < (int)files.size(); i++) {
        String fullFileName = toLower(files[i].name.name + files[i].name.extension);
        if (!filter2.empty() && fullFileName.findFirst(filter2)<0) continue;
        bool isDir = files[i].attributes & DOS_ATTR_SUBDIR;
        if (isDir) {
          if (j == 0) {
            ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0,0,0,0));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(0,0,0,0.5));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0,0,0,0));
            if (ImGui::Button((files[i].name.name+"##DIALOGLOADSAVEDIRBUTTON"+String::fromInt(i)).c_str())) {
              paths[mode] += files[i].name.name + files[i].name.extension + "/";
              paths[mode] = SHORTFILENAME(paths[mode]);
              fileNames[mode] = "";
              resize2(fileNames[mode],NAMEMAXHERE);
              needsRescanFiles = true;
              ImGui::SetScrollY(0);
            } else {
              //if (!previewOn) drawToolTip(files[i].name.name.c_str());
            }
            ImGui::PopStyleColor();
            ImGui::PopStyleColor();
            ImGui::PopStyleColor();
          } 
          if (j == 1) {
            ImGui::Text("DIR");
          }
          if (j == 2) {
            ImGui::Text("");
          }
          if (j == 3) {
            FileTime t = files[i].date;
            ImGui::Text("%02d.%02d.%04d %02d:%02d.%02d",t.day,t.month,t.year,t.hour,t.minute,t.second);
          }
        } else {
          if (j == 0) {
            ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0,0,0,0));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(0,0,0,0.5));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0,0,0,0));
            if (ImGui::Button((files[i].name.name+"##DIALOGLOADSAVEFILEBUTTON"+String::fromInt(i)).c_str())) {
              fileNames[mode] = files[i].name.name + files[i].name.extension;
              if (previewOn) {
                String p = paths[mode]; 
                String f = fileNames[mode];
                f.resize((int)strlen(f.c_str()));
                previewAspect = updateToolTip(preview, previewWidth, previewHeight, p.c_str(), f.c_str());
                updatePreview();
              }
              resize2(fileNames[mode],NAMEMAXHERE);
            } else {
              //if (!previewOn) drawToolTip((files[i].name.name + files[i].name.extension).c_str());
            }
            if (fullFileName==scrollToFileName) {ImGui::SetScrollHere();}
            ImGui::PopStyleColor();
            ImGui::PopStyleColor();
            ImGui::PopStyleColor();
          }
          if (j == 1) {
            ImGui::Text("%s",files[i].name.extension.c_str());
          }
          if (j == 2) {
            ImGui::Text("%db",files[i].size);
          }
          if (j == 3) {
            FileTime t = files[i].date;
            ImGui::Text("%02d.%02d.%04d %02d:%02d.%02d",t.day,t.month,t.year,t.hour,t.minute,t.second);
          }
        }
      }
      ImGui::NextColumn();
    }
    ImGui::PopStyleVar();  
    initColumns = false;
    ImGui::EndChild();
  }
  ImGui::Separator();
  ImGui::PushItemWidth((float)w);
  ImGui::Text("Filename");
  DIALOGKEYSHERE(); ImGui::InputText("##DIALOGLOADSAVEFILENAME",&fileNames[mode][0],NAMEMAXHERE); TOOLTIP("The current filename")
  ImGui::PopItemWidth();
  ImGui::Separator();
  if (ImGui::Button(combined(String(proceedButton[mode])+String("##DIALOGLOADSAVEPROCEED")).c_str())) {
    lastPath = paths[mode];
    loadSaveFunc = NULL;

    String fileName = fileNames[mode];
    fileName.resize((int)strlen(fileName.c_str()));

    if (fileName.empty() && toLower(proceedButton[mode])!="select") {
      dialogOverwriteDone = true;
    } else {
      if (funcs[mode]!=NULL) {
        loadSaveFunc = funcs[mode]; 
        loadSaveShortPath = paths[mode]; 
        loadSaveLongFileName = fileName;
        if (toLower(proceedButton[mode])=="save") {
          if (loadSaveLongFileName.find(".")<0) {loadSaveLongFileName += dialogDefaultExtension[mode];}
          dialogOverwrite(true);
        } else {
          callLoadSaveFunc();
          dialogOverwriteDone = true;
        }
      } else dialogOverwriteDone = true;
    }
    //ImGui::CloseCurrentPopup(); (this done via dialogOverwriteDone)
  } else TOOLTIP("Go on with this and use the file/folder");

  if (dialogOverwriteDone) {
    dialogOverwriteDone = false;
    ImGui::CloseCurrentPopup();
  } 

  ImGui::SameLine();
  if (ImGui::Button("Close##DIALOGLOADSAVECLOSE")) {
    lastPath = paths[mode];
    ImGui::CloseCurrentPopup();
  } else TOOLTIP("Don't proceed with this and return");
  DIALOGEND()
  if (scrollToHelper>0) scrollToHelper--; else scrollToFileName="";
}

Array<String> fileErrors;
void errorWindow(bool openIt) {
  static const char *windowName = "Error window";
  static bool windowOpen = false;
  if (openIt) {
    windowOpen = true;
    return;
  }
  if (windowOpen) {
    int w = currentCanvas->width; int h = currentCanvas->height;
    ImGui::SetNextWindowPos(ImVec2((float)currentCanvas->screenPosX,(float)currentCanvas->screenPosY));
    ImGui::Begin(windowName,&windowOpen);
    ImGui::SetWindowSize(ImVec2((float)w,(float)h));
    ImGui::TextColored(ImVec4(1,0,0,1), "!!Some errors occured!!");
    ImGui::Text("Here you see the files that caused problems when reloading them.");
    ImGui::Text("Most probably they wheren't saved rightly to the drive.");
    ImGui::Text("Failing files:");
    ImVec2 cursor = ImGui::GetCursorScreenPos();
    ImGui::BeginChild("DIALOGFILEERRORSCHILD", ImVec2((float)(w-40),(float)(main_window_yres-cursor.y-30)));
    for (int i = 0; i < (int)fileErrors.size(); i++) {
      ImGui::TextColored(ImVec4(1,0,0,1),"%s",fileErrors[i].last(50).c_str());
    }
    ImGui::EndChild();
    if (roundButton("Close error window##DIALOGFILEERRORSCLOSE",true)) {
      windowOpen = false;
    } else toolTip("Just close this view");
    ImGui::End();
    if (!windowOpen) fileErrors.clear();
  } else {
    ImGui::SetNextWindowPos(ImVec2((float)(main_window_xres-64),0));
    ImGui::Begin(windowName, NULL, ImVec2(1,1),0.0,FROZENWINDOW);
    ImGui::SetWindowSize(ImVec2(1,1));
    ImGui::End();
  }
}
