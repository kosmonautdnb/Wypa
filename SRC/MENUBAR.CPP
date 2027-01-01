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
#include "MENUBAR.HPP"
#include "CONFIG.HPP"
#include "STL/GL.H"
#include "IMGUI/IMGUIGL.HPP"
#include "SVG.HPP"
#include "LAYERS.HPP"
#include "COLORFLD.HPP"
#include "STL/DOS.HPP"
#include "DIALOGS.HPP"
#include "UNDO.HPP"
#include "TOOLS.HPP"
#include "TEXT.HPP"
#include "TOOLBAR.HPP"
#include "FILTER.HPP"
#include "HOTKEYS.HPP"
#include "STL/IMAGE.HPP"
#include "GALLERY.HPP"
#include "LAYERV.HPP"
#include "SERIALZE.HPP"
#include <math.h>

int menuBar_height = 17;
unsigned int undoBlink = 0;
unsigned int selectionBlink = 0;
unsigned int picturesBlink = 0;

float mouseSensitivity = 3;

extern String lastUsedImageFileName;

String hex2_(int v) {
  const char *h="0123456789ABCDEF";
  String r;
  r.resize(2);
  r[0] = h[v / 16];
  r[1] = h[v & 15];
  return r;
}

void dosShell();
void tinyWait();

String timeDescString() {
  //int rtc_seconds = rtcRead(0);
  int rtc_minutes = rtcRead(2);
  int rtc_hours   = rtcRead(4);
  int rtc_weekday = rtcRead(6);
  int rtc_day     = rtcRead(7);
  int rtc_month   = rtcRead(8);
  int rtc_year    = rtcRead(9);
  const char *day[8] ={"Mon","Tue","Wed","Thu","Fri","Sat","Sun","Sun"};
  return hex2_(rtc_day)+"."+hex2_(rtc_month)+"."+hex2_(rtc_year)+" "+String(day[(rtc_weekday-2)&7])+" "+hex2_(rtc_hours)+":"+hex2_(rtc_minutes);
}

String extensiveTimeDescString() {
  int rtc_seconds = rtcRead(0);
  int rtc_minutes = rtcRead(2);
  int rtc_hours   = rtcRead(4);
  int rtc_weekday = rtcRead(6);
  int rtc_day     = rtcRead(7);
  int rtc_month   = rtcRead(8);
  int rtc_year    = rtcRead(9);
  const char *day[8] ={"Monday","Tuesday","Wednesday","Thursday","Friday","Saturday","Sunday","Sunday"};
  const char *months[12] = {"January","February","March","April","May","June","July","August","September","October","November","December"};
  int k = ((rtc_month & 15)+(rtc_month/16*10)); if (k > 0) k--;
  return String(day[(rtc_weekday-2)&7]) + "," + hex2_(rtc_day)+"."+months[k % 12]+" 20"+hex2_(rtc_year)+","+hex2_(rtc_hours)+":"+hex2_(rtc_minutes) + ":" + hex2_(rtc_seconds);
}

void setMouseSensitivity() {
    mouseSpeed = pow(1.1,mouseSensitivity)-0.1-0.75;
}

void initMenuBar() {
  setMouseSensitivity();
}

void freeMenuBar() {
}

void takeScreenShot() {
  RGBAImage img;
  img.data = glFrameBuffer;
  img.width = glFrameBufferWidth;
  img.height = glFrameBufferHeight;
  int newWidth = (int)(img.width * aspectRatio * main_window_yres/main_window_xres);
  img = img.getResized(newWidth,img.height);
  memset(glFrameBuffer,0xff,glFrameBufferWidth*glFrameBufferHeight*sizeof(unsigned int));
  if (refreshMasked) glRefreshMasked(); else glRefresh();
  static int c = -1; c++;
  img.savePNG(combined(String("SCN")+String::fromInt(c)+String(".PNG")).c_str());
  img.free();
}


void horzSep() {
  ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(1.f,1.f,1.f,0.625f));
  ImGui::Text("|");
  ImGui::PopStyleColor();
}

void flashLayer(Layer *l) {
  if (l == NULL) return;
  for (int i = 0; i < l->width*l->height;i++) l->pixelStates[i] |= PIXELSTATE_OUTLINE; 
  l->hasOutline = true; clearOutlineAfterNextPaint = true; blitOutlineSolidOneFrame = true; 
  tinyWait();
}

void flashCurrentLayers() {
  for (int i = 0; i < (int)currentCanvas->layers.size(); i++) {
    Layer *l = currentCanvas->layers[i]; if (l->state.active || l->state.selected) flashLayer(l);
  }
}

void drawMenuBar() {
  static int screenShot = 0;
  static int red = 0; if (red > 0) red--;
  static int red2 = 0; if (red2 > 0) red2--;
  if (screenShot > 0) {
    screenShot--;
    if (screenShot == 0) takeScreenShot();
  }
  bool on = false;
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10,1));
  ImGui::PushStyleColor(ImGuiCol_MenuBarBg,ImVec4(0.f,0.f,0.f,1.f));
  ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(1.f,1.f,1.f,1.f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(0.f,0.f,0.f,1.f));
  ImGui::PushStyleColor(ImGuiCol_HeaderHovered,ImVec4(0.1f,0.1f,0.1f,1));
  double canvasPixelCenterX = currentCanvas->width/2 + currentCanvas->screenPosX;
  double canvasPixelCenterY = currentCanvas->height/2 + currentCanvas->screenPosY;
  if (ImGui::BeginMainMenuBar()) {
    SVG *svg = &svgs["appicon"];
    ImVec2 cursor = ImGui::GetCursorScreenPos(); 
    cursor.x -= 7-2+4;
    ImGui::SetCursorScreenPos(cursor); 
    ImVec2 cursor2 = cursor;
    ImGui::Image((ImTextureID)0,ImVec2((float)(svg->w+7*5),(float)svg->h),ImVec2(0,0),ImVec2(0,0),ImVec4(0,0,0,0));
    if (ImGui::IsItemHovered()&&ImGui::IsMouseClicked(0)) {dialogAbout(true);}
    cursor.y += 1;
    ImGui::GetWindowDrawList()->AddImage((ImTextureID)svg->glHandle,ImVec2(cursor.x+0,cursor.y+0),ImVec2(cursor.x+svg->w,cursor.y+svg->h),ImVec2(0,0),ImVec2(1,1),red>0&&red<10 ? 0xff0000c0:0xff808080);
    if (ImGui::IsMouseHoveringRect(ImVec2(cursor.x+0,cursor.y+0),ImVec2(cursor.x+svg->w,cursor.y+svg->h))) red = 20;
    toolTip("Info: Wypa version %d.%02d", version / 100, version % 100);
    ImGui::SameLine();
    cursor2.x += svg->w+3;

    cursor2.x += 1-2;
    ImGui::SetCursorScreenPos(cursor2);
    ImGui::TextColored(red2>0&&red2<10?ImVec4(1,0,0,1):ImVec4(1,1,1,1),"WYPA"); if (ImGui::IsItemHovered()) red2 = 20;
    ImGui::SameLine();
    cursor2.x += 7+2 + 7*4-7-1;
    ImGui::SameLine();

    ImGui::SetCursorScreenPos(cursor2);
    horzSep();
    ImGui::SameLine();
    cursor2.x += 4+2+2+1+2;
    ImGui::SetCursorScreenPos(cursor2);

    static bool loadedAnything = false; if (!loadedAnything) {for (int i1 = 0; i1 < (int)canvas.size(); i1++) {if (canvas[i1]->layers.size() > 0) loadedAnything = true;}}
    static double k = 0; k += timeDelta; k = fmod(k,2*100); int k2 = (int)(k*4);

    bool hasShell = false;
    bool mouseCapturingAvailable = true;
#if defined(__WATCOMC__) || defined(__DJGPP__)
    mouseCapturingAvailable = false; // mouse capturing from host OS maybe only available in non DOS builds
    hasShell = true;
#ifdef __WATCOMC__
#if __WATCOMC__ < 1200
    hasShell = false;
#endif // __WATCOMC__
#endif // __WATCOMC__
#endif // defined(__WATCOMC__) || defined(__DJGPP__)

    String settingsString = "Settings"; if (!settingsFileName.empty()) settingsString += " <"+settingsFileName.last(16)+">";
    settingsString += "##MENUSETTINGSSTRING";

    if (!loadedAnything) {
      if (ImGui::BeginMenu("File")) {
        on = true;
        if (ImGui::MenuItem("New image")) {dialogNewImage(true);}
        ImGui::Separator();
        if (ImGui::MenuItem("Load wyp image")) {dialogLoadSave(true,DIALOG_LOADIMAGE);}
        if (ImGui::MenuItem("Load any image as a single layer")) {dialogLoadSave(true,DIALOG_IMPORTIMAGE);}
        ImGui::Separator();
        if (ImGui::BeginMenu("Insert layer(s) from")) {
          if (ImGui::MenuItem("Insert image layer(s)")) {dialogLoadSave(true,DIALOG_INSERTIMAGELAYERS);}
          if (ImGui::MenuItem("Insert psd layers (experimental)")) {dialogLoadSave(true,DIALOG_INSERTPSD);}
          if (ImGui::MenuItem("Insert svg layer (experimental)")) {dialogLoadSave(true,DIALOG_INSERTSVG);}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Specialized/palettized")) {
          if (ImGui::MenuItem("Import folder into single layer")) {dialogImportFolder(true);}
          if (ImGui::MenuItem("Palette from (paletted) image")) {dialogLoadSave(true,DIALOG_PALETTEFROMPICTURE);}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Operating system")) {
          if (ImGui::MenuItem("Show file information")) {dialogLoadSave(true,DIALOG_FILEINFORMATION);}
          if (ImGui::MenuItem("Find file")) {dialogLoadSave(true,DIALOG_FINDFILE);}
          ImGui::Separator();
          if (ImGui::MenuItem("Tiny textfile editor")) {dialogLoadSave(true,DIALOG_EDITTEXTFILE);}
          if (mouseCapturingAvailable) {
            ImGui::Separator();
            if (ImGui::MenuItem("Captured mouse", "<F1>", captureMouse)) { captureMouse = !captureMouse; }
          }
          ImGui::EndMenu();
        }
        ImGui::Separator();
        //if (ImGui::MenuItem("Undo enabled", NULL, useUndo, true)) { useUndo = !useUndo; if (!useUndo) clearUndos();}
        //ImGui::Separator();
        if (ImGui::MenuItem(settingsString.c_str())) {dialogSettings(true);}
        ImGui::Separator();
        if (ImGui::MenuItem("Exit Wypa")) {dialogExit(true);}
        ImGui::EndMenu();
      }
    } else {
      if (ImGui::BeginMenu("File")) {
        on = true;
        if (ImGui::MenuItem("New image")) {dialogNewImage(true);}
        ImGui::Separator();
        if (ImGui::MenuItem("Load wyp image")) {dialogLoadSave(true,DIALOG_LOADIMAGE);}
        if (ImGui::MenuItem("Save wyp image")) {dialogLoadSave(true,DIALOG_SAVEIMAGE);}
        if (ImGui::MenuItem("Save as new version",NULL,false, !lastUsedImageFileName.empty())) {dialogLoadSave(true,DIALOG_SAVEIMAGEASNEWVERSION);}
        if (ImGui::MenuItem("Load any image as a single layer")) {dialogLoadSave(true,DIALOG_IMPORTIMAGE);}
        ImGui::Separator();
        if (ImGui::BeginMenu("Insert layer(s) from")) {
          if (ImGui::MenuItem("Insert image layer(s)")) {dialogLoadSave(true,DIALOG_INSERTIMAGELAYERS);}
          if (ImGui::MenuItem("Insert psd layers (experimental)")) {dialogLoadSave(true,DIALOG_INSERTPSD);}
          if (ImGui::MenuItem("Insert svg layer (experimental)")) {dialogLoadSave(true,DIALOG_INSERTSVG);}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Export png")) {dialogLoadSave(true,DIALOG_EXPORTPNG);}
        if (ImGui::MenuItem("Save selected layer(s) as single png")) {dialogLoadSave(true,DIALOG_EXPORTLAYERS);}
        if (ImGui::MenuItem("Save selected layer(s) as multiple pngs")) {dialogLoadSave(true,DIALOG_EXPORTLAYERSRAW);}
        ImGui::Separator();
        if (ImGui::BeginMenu("Specialized/palettized")) {
          if (ImGui::MenuItem("Import folder into single layer")) {dialogImportFolder(true);}
          if (palette.size()>0 && palette.size()<=256) {
            if (ImGui::MenuItem("Export tga (paletted)")) {dialogLoadSave(true,DIALOG_EXPORTTGA);}
          }
          if (ImGui::MenuItem("Palette from (paletted) image")) {dialogLoadSave(true,DIALOG_PALETTEFROMPICTURE);}
          ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Operating system")) {
          if (ImGui::MenuItem("Show file information")) {dialogLoadSave(true,DIALOG_FILEINFORMATION);}
          if (ImGui::MenuItem("Find file")) {dialogLoadSave(true,DIALOG_FINDFILE);}
          ImGui::Separator();
          if (ImGui::MenuItem("Tiny textfile editor")) {dialogLoadSave(true,DIALOG_EDITTEXTFILE);}
          ImGui::Separator();
          if (hasShell) {
            if (ImGui::MenuItem("Open a shell")) {dosShell();}
            ImGui::Separator();
          }
          if (ImGui::MenuItem("Save user interface screenshot")) {screenShot = 2;}
          if (mouseCapturingAvailable) {
            ImGui::Separator();
            if (ImGui::MenuItem("Captured mouse", "<F1>", captureMouse)) { captureMouse = !captureMouse; }
          }
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete all pictures")) {dialogDeleteAllPictures(true);}
        ImGui::Separator();
        if (ImGui::MenuItem(settingsString.c_str())) {dialogSettings(true);}
        ImGui::Separator();
        if (ImGui::MenuItem("Exit Wypa")) {dialogExit(true);}
        ImGui::EndMenu();
      }
      if (ImGui::BeginMenu("Edit")) {
        bool hasSelection = currentCanvas->hasSelection();
        on = true;
        bool one = false;
        UNUSED(one);
        int count = 0;
        for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected || currentCanvas->layers[i]->state.active) {one = true; count++;}
        if (useUndo) {
          String undoSuffix = hasMergeLayerUndo() ? (isMergeOrDeleteLayerUndo ? " (unmerge)" : " (undelete)") : "";
          bool isUnDelete = hasMergeLayerUndo() && (!isMergeOrDeleteLayerUndo);
          if (ImGui::MenuItem(combined(String("Undo[") + String::fromInt(availableUndos) + String("]") + undoSuffix + "##UNDO").c_str(),NULL,false,availableUndos>0||isUnDelete)) {undo();}
          if (ImGui::MenuItem("Redo",NULL,false,availableRedos>0)) {redo();}
          ImGui::Separator();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Fill selection (paint mode)","<=>",false,count > 0)) {beforeUndoPoint();paintSelection(1.f);afterUndoPoint();}
        if (ImGui::MenuItem("Fill selection (direct color)","<INS>",false,count > 0)) {beforeUndoPoint();currentCanvas->fillSelectionWithColor(getUIntColor(foregroundColor));afterUndoPoint();}
        if (ImGui::MenuItem("Fill selection (direct alpha)",NULL,false,count > 0)) {beforeUndoPoint();currentCanvas->fillSelectionWithAlpha((unsigned char)(getUIntColor(foregroundColor)>>24));beforeUndoPoint();}
        if (ImGui::MenuItem("Erase selection","<DEL>",false,count > 0)) {beforeUndoPoint();currentCanvas->fillSelectionWithColor(0x00000000);afterUndoPoint();}
        ImGui::Separator();
        if (ImGui::MenuItem("Antialias selected",NULL,false,hasSelection)) {beforeUndoPoint();currentCanvas->antialiasSelected();afterUndoPoint();}
        ImGui::Separator();
        if (ImGui::BeginMenu("Simple color modifications")) {
          if (ImGui::MenuItem("Normalize",NULL,false,count == 1)) {beforeUndoPoint();currentCanvas->normalize();afterUndoPoint();}
          if (ImGui::MenuItem("Set color component(s)",NULL,false,count == 1)) {dialogSetColorComponents(true);}
          if (ImGui::MenuItem("Greyscale",NULL,false,count == 1)) {beforeUndoPoint();currentCanvas->greyScale();afterUndoPoint();}
          ImGui::Separator();
          if (ImGui::MenuItem("Contrast and brightness",NULL,false,count == 1)) {dialogContrastAndBrightness(true);}
          if (ImGui::MenuItem("Color matrix",NULL,false,count == 1)) {dialogColorMatrixDirect(true);}
          if (ImGui::MenuItem("Gradiation curves",NULL,false,count == 1)) {dialogGradiationCurves(true);}
          if (ImGui::MenuItem("Color balance",NULL,false,count == 1)) {dialogColorBalance(true);}
          ImGui::Separator();
          if (ImGui::MenuItem("Simple white balance",NULL,false,count == 1)) {beforeUndoPoint();currentCanvas->whiteBalance();afterUndoPoint();}
          if (ImGui::MenuItem("Color temperature [incomplete]",NULL,false,count == 1)) {dialogTemperature(true);}
          ImGui::Separator();
          if (ImGui::MenuItem("Invert color",NULL,false,count>0)) {beforeUndoPoint();currentCanvas->invertColor();afterUndoPoint();}
          if (ImGui::MenuItem("Invert alpha (no premul)",NULL,false,count>0)) {beforeUndoPoint();currentCanvas->invertAlpha();afterUndoPoint();}
          ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Transparency")) {
          if (ImGui::MenuItem("Turn white to alpha",NULL,false,count == 1)) {beforeUndoPoint();currentCanvas->convertColorToAlpha(1);afterUndoPoint();}
          if (ImGui::MenuItem("Turn black to alpha",NULL,false,count == 1)) {beforeUndoPoint();currentCanvas->convertColorToAlpha(0);afterUndoPoint();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Undo enabled",NULL,useUndo,true)) {useUndo = !useUndo; if (!useUndo) clearUndos();}
        ImGui::EndMenu();
      } else {
        ImVec2 minB = ImGui::GetItemRectMin();
        ImVec2 maxB = ImGui::GetItemRectMax();
        maxB.x--;
        maxB.y--;
        static unsigned int lastMenuUndoBlink = 0;
        if (lastMenuUndoBlink != undoBlink) {
          ImGui::GetWindowDrawList()->AddRectFilled(minB,maxB,0x08ffffff);
          lastMenuUndoBlink = undoBlink;
          //tinyWait();
        }
      }
      if (ImGui::BeginMenu("Image")) {
        on = true;
        if (ImGui::MenuItem("Image properties")) {dialogCanvas(true);}
        if (ImGui::MenuItem("Resize image")) {dialogImageResize(true);}
        ImGui::Separator();
        if (ImGui::MenuItem("Fit canvas to layers")) {currentCanvas->fitCanvasToLayers();}
        if (ImGui::MenuItem("Crop canvas by alpha")) {currentCanvas->cropCanvasByAlpha(1);}
        if (ImGui::MenuItem("Fit canvas to selection")) {currentCanvas->fitCanvasToSelection();}
        ImGui::Separator();
        if (ImGui::BeginMenu("Transform image")) {
          if (ImGui::MenuItem("Mirror horizontally")) {currentCanvas->mirrorHorizontally();}
          if (ImGui::MenuItem("Mirror vertically")) {currentCanvas->mirrorVertically();}
          if (ImGui::MenuItem("Rotate +90 degrees")) {currentCanvas->rotate90DegreesForward();}
          if (ImGui::MenuItem("Rotate -90 degrees")) {currentCanvas->rotate90DegreesBackward();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Duplicate picture")) {duplicatePicture(false);}
        if (ImGui::MenuItem("Duplicate picture (flattened)")) {duplicatePicture(true);}
        ImGui::EndMenu();
      }
      if (ImGui::BeginMenu("Layer")) {
        on = true;
        bool one = false;
        int count = 0;
        bool oneLocked = false;
        for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected || currentCanvas->layers[i]->state.active) {one = true; count++; if (currentCanvas->layers[i]->state.lockBits & LOCK_USER) oneLocked = true;}
        if (ImGui::MenuItem("Add layer")) {dialogAddLayer(true);}
        if (ImGui::MenuItem("Insert layer like this layer",NULL,false,count == 1)) {currentCanvas->insertLayerLikeThisLayer();}
        if (ImGui::MenuItem("Delete layer(s)",NULL,false,one)) {dialogDeleteLayers(true);}
        if (ImGui::MenuItem("Duplicate layer(s)",NULL,false,one)) {dialogDuplicate(true);}
        ImGui::Separator();
        if (ImGui::BeginMenu("Special layers")) {
          if (ImGui::MenuItem("Insert text layer")) {currentCanvas->insertTextLayer(); switchTool(TOOL_TEXT);}
          if (ImGui::MenuItem("Insert adjustment layer")) {currentCanvas->insertAdjustmentLayer(); }
          bool tileMapPossible = count == 1 && (currentCanvas->getActiveLayer() != NULL && currentCanvas->getActiveLayer()->type == LAYERTYPE_BASIC);
          if (ImGui::MenuItem("Insert tilemap layer with this layers tiles",NULL,false,tileMapPossible)) {dialogInsertTileMapLayer(true); }
          if (ImGui::MenuItem("Duplicate layer as reference",NULL,false,currentCanvas->getActiveLayer()!=NULL)) {currentCanvas->duplicateLayerAsReference(currentCanvas->getActiveLayer());}
          if (ImGui::MenuItem("Insert merge of layer(s)",NULL,false,count > 0)) {currentCanvas->insertMergeOfLayers();}
          ImGui::Separator();
          if (ImGui::MenuItem("Insert group")) {currentCanvas->insertGroup();}
          if (ImGui::MenuItem("Delete group", NULL, false, currentCanvas->selectedGroup>=0)) {currentCanvas->deleteGroup();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Split layer")) {
          if (ImGui::MenuItem("Split layer into RGB (Add)", NULL, false, currentCanvas->getActiveLayer()!=NULL)) {currentCanvas->splitLayer(0);}
          if (ImGui::MenuItem("Split layer into CMY (Sub)", NULL, false, currentCanvas->getActiveLayer()!=NULL)) {currentCanvas->splitLayer(3);}
          if (ImGui::MenuItem("Split layer into WGBC (not precise)", NULL, false, currentCanvas->getActiveLayer()!=NULL)) {currentCanvas->splitLayer(1);}
          if (ImGui::MenuItem("Split layer into CL (not precise)", NULL, false, currentCanvas->getActiveLayer()!=NULL)) {currentCanvas->splitLayer(2);}
          ImGui::Separator();
          if (ImGui::MenuItem("Insert alpha mask above layer(s)",NULL,false,count > 0)) {currentCanvas->insertAlphaMasks();}
          if (ImGui::MenuItem("Apply alpha mask to selected below",NULL,false,count==2)) {currentCanvas->applyAlphaMaskToBelow();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Hide all layers")) {currentCanvas->showAllLayers(false);}
        if (ImGui::MenuItem("Show all layers")) {currentCanvas->showAllLayers(true);}
        if (ImGui::MenuItem("Select all layers")) {currentCanvas->selectAllLayers();}
        ImGui::Separator();
        if (ImGui::MenuItem("Copy layer(s)","CTRL<c>",false,one)) {currentCanvas->copy();}
        if (ImGui::MenuItem("Paste","CTRL<v>",false,copyLayer != NULL)) {currentCanvas->paste();}
        ImGui::Separator();
        if (ImGui::MenuItem("Bake layer(s) (and rasterize)",NULL,false,one)) {dialogBakeLayers(true);}
        if (ImGui::MenuItem("Merge down layer(s)",NULL,false,count > 1)) {dialogMergeDown(true);}
        ImGui::Separator();
        if (ImGui::BeginMenu("Convert layer(s)")) {
          if (ImGui::MenuItem("Convert layer(s) from alpha to premul",NULL,false,one)) {beforeUndoPoint();currentCanvas->convertFromAlphaToPremul();afterUndoPoint();}
          if (ImGui::MenuItem("Convert layer(s) from premul to alpha (don't)",NULL,false,one)) {beforeUndoPoint();currentCanvas->convertFromPremulToAlpha();afterUndoPoint();}
          if (ImGui::MenuItem("Convert layer(s) from tilemap to bitmap",NULL,false,one)) {beforeUndoPoint();currentCanvas->convertFromTilemapToBitmap();afterUndoPoint();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Color reduce")) {
          if (ImGui::MenuItem("Quantized palette from layer",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogQuantizePalette(true);}
          if (ImGui::MenuItem("Quantize layer(s) to palette",NULL,false,one)) {beforeUndoPoint();currentCanvas->quantizeLayers();afterUndoPoint();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Transform layer(s)")) {
          if (ImGui::MenuItem("Zoom layer(s) by",NULL,false,one)) {dialogZoomLayers(true);}
          if (ImGui::MenuItem("Mirror horizontally",NULL,false,one)) {currentCanvas->mirrorHorizontallyLayers();}
          if (ImGui::MenuItem("Mirror vertically",NULL,false,one)) {currentCanvas->mirrorVerticallyLayers();}
          if (ImGui::MenuItem("Rotate +90 degrees",NULL,false,one)) {currentCanvas->rotate90DegreesForwardLayers();}
          if (ImGui::MenuItem("Rotate -90 degrees",NULL,false,one)) {currentCanvas->rotate90DegreesBackwardLayers();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Layer properties",NULL,false,currentCanvas->getActiveLayer()!=NULL)) {dialogUpdateLayer(true);}
        if (ImGui::MenuItem("Resize layer by repetition",NULL,false,count == 1 && currentCanvas->getActiveLayer()!=NULL)) {dialogResizeLayerByRepetition(true);}
        ImGui::Separator();
        if (ImGui::MenuItem("Expand layer area by two",NULL,false,count == 1 && currentCanvas->getActiveLayer()!=NULL)) {Layer *l = currentCanvas->getActiveLayer(); beforeUndoPoint();l->enlargenLayerBy(l->width/2, l->height/2, l->width/2, l->height/2);afterUndoPoint(); flashLayer(l);}
        if (ImGui::MenuItem("Crop layer(s) by alpha",NULL,false,one)) {beforeUndoPoint();currentCanvas->cropLayersByAlpha(1);afterUndoPoint(); flashCurrentLayers();}
        if (ImGui::MenuItem("Delete layer(s) pixels by canvas",NULL,false,one)) {dialogCropByCanvas(true);}
        ImGui::Separator();
        if (ImGui::BeginMenu("Lock/unlock layer(s)")) {
          if (ImGui::MenuItem("Lock layer(s)",NULL,false,one)) {currentCanvas->lockLayers(true);}
          if (ImGui::MenuItem(oneLocked ? "*Unlock layer(s)##DRAWMENUBARUNLOCK" : "Unlock layer(s)##DRAWMENUBARUNLOCK",NULL,false,one)) {currentCanvas->lockLayers(false);}
          ImGui::Separator();
          bool valid = count==1 && currentCanvas->getActiveLayer()!=NULL;
          bool opaque = valid && currentCanvas->getActiveLayer()->toolInfo.justPaintOnAlpha;
          if (ImGui::MenuItem(opaque ? "*Paint by alpha##DRAWMENUBAROPAQUE": "Paint by alpha##DRAWMENUBAROPAQUE",NULL,false,valid)) {currentCanvas->getActiveLayer()->toolInfo.justPaintOnAlpha = !currentCanvas->getActiveLayer()->toolInfo.justPaintOnAlpha;}
          ImGui::EndMenu();
        }
        ImGui::EndMenu();
      }
      if (ImGui::BeginMenu("Selection")) {
        on = true;
        bool one = false;
        UNUSED(one);
        int count = 0;
        for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected || currentCanvas->layers[i]->state.active) {one = true; count++;}
        if (ImGui::MenuItem("Select all","SHIFT<A>")) {beforeUndoPoint();currentCanvas->selectAll();afterUndoPoint();}
        if (ImGui::MenuItem("Select none","SHIFT<N>")) {beforeUndoPoint();currentCanvas->selectNone(true);afterUndoPoint();}
        if (ImGui::MenuItem("Invert selection","SHIFT<I>")) {beforeUndoPoint();currentCanvas->invertSelection();afterUndoPoint();}
        ImGui::Separator();
        if (ImGui::MenuItem("Expand/shrink selection")) {dialogExpandShrinkSelection(true);}
        if (ImGui::MenuItem("Select by alpha")) {dialogSelectByAlpha(true);}
        if (ImGui::MenuItem("Selection as outline")) {beforeUndoPoint(); currentCanvas->selectionAsOutline(); afterUndoPoint();}
        if (ImGui::MenuItem("Extrude selection")) {dialogExtrudeSelection(true);}
        ImGui::Separator();
        if (ImGui::BeginMenu("Layer selection options")) {
          if (ImGui::MenuItem("Apply selections to active layer",NULL,false,count>1&&(currentCanvas->getActiveLayer()!=NULL))) {currentCanvas->getLayerSelectionFromLayers(currentCanvas->getActiveLayer());}
          if (ImGui::MenuItem("Clear all other layer selections",NULL,false,(currentCanvas->getActiveLayer()!=NULL))) {currentCanvas->clearAllOtherLayerSelections(currentCanvas->getActiveLayer());}
          ImGui::EndMenu();
        }
        ImGui::EndMenu();
      } else {
        ImVec2 minB = ImGui::GetItemRectMin();
        ImVec2 maxB = ImGui::GetItemRectMax();
        maxB.x--;
        maxB.y--;
        static unsigned int lastMenuSelectionBlink = 0;
        if (lastMenuSelectionBlink != selectionBlink) {
          ImGui::GetWindowDrawList()->AddRectFilled(minB,maxB,0x40ffffff);
          lastMenuSelectionBlink = selectionBlink;
          tinyWait();
        }
      }
      if (ImGui::BeginMenu("View")) {
        on = true;
        bool selected;
        int count = 0;
        for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected || currentCanvas->layers[i]->state.active) {count++;}
        if (ImGui::MenuItem("Gallery",NULL,galleryVisible)) {galleryVisible = !galleryVisible;}
        if (ImGui::MenuItem("Paint mode grid")) {dialogLayerModes(true);}
        ImGui::Separator();
        if (ImGui::BeginMenu("Monitor setup")) {
          if (ImGui::MenuItem("Monitor calibration",NULL,hasMonitorCalibration)) {dialogMonitorGamma(true);}
          if (ImGui::MenuItem("Dither calibrated monitor colors",NULL,monitorColorsDithered&&hasMonitorCalibration,hasMonitorCalibration)) {monitorColorsDithered = !monitorColorsDithered; shouldUpdateAll = true; reGenMonitorGamma();}
          selected = aspectRatio == 16.0/9.0; if (ImGui::MenuItem("Aspect ratio 16:9",NULL,&selected)) {aspectRatio = selected?16.0/9.0:(double)glFrameBufferWidth/glFrameBufferHeight; reloadIcons(); reScaleTexts(); shouldUpdateAll = true;}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Rotation & zoom")) {
          if (ImGui::MenuItem("Zoom to 100%","<j>")) {currentCanvas->control.zoomTo(currentCanvas,canvasPixelCenterX,canvasPixelCenterY,100.f);}
          if (ImGui::MenuItem("Zoom to 200%")) {currentCanvas->control.zoomTo(currentCanvas,canvasPixelCenterX,canvasPixelCenterY,200.f);}
          ImGui::Separator();
          if (ImGui::MenuItem("Canvas rotation to 0 degrees",NULL,false,currentCanvas->control.rotation != 0)) {currentCanvas->control.rotation = 0; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Rotate canvas by +45 degrees")) {currentCanvas->control.addAngle(currentCanvas,45);} else toolTip("You can rotate freely by pressing ALT+SHIFT and move the mouse");
          if (ImGui::MenuItem("Rotate canvas by -45 degrees")) {currentCanvas->control.addAngle(currentCanvas,-45);} else toolTip("You can rotate freely by pressing ALT+SHIFT and move the mouse");
          ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Zoom in","<+>")) {currentCanvas->control.zoomBy(currentCanvas,canvasPixelCenterX,canvasPixelCenterY,zoomStep);}
        if (ImGui::MenuItem("Zoom out","<->")) {currentCanvas->control.zoomBy(currentCanvas,canvasPixelCenterX,canvasPixelCenterY,1.f/zoomStep);}
        ImGui::Separator();
        if (ImGui::BeginMenu("View locations")) {
          static bool wasStored = false;
          if (ImGui::MenuItem("Fit to view","SHIFT<F>")) {currentCanvas->fitCanvas(); shouldUpdateAll = true;}
          if (ImGui::MenuItem("Center view")) {currentCanvas->centerCanvas(); shouldUpdateAll = true;}
          if (ImGui::MenuItem("Scroll to layer origin","SHIFT<L>", false, count == 1)) {currentCanvas->scrollToLayerOrigin(); shouldUpdateAll = true;}
          ImGui::Separator();
          if (ImGui::MenuItem("Store scroll setting")) {currentCanvas->storeScroll(); wasStored = true;}
          if (ImGui::MenuItem("Restore scroll setting","SHIFT<R>",false,wasStored)) {currentCanvas->restoreScroll(); shouldUpdateAll = true;}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Workspace appearance")) {
          if (ImGui::MenuItem("Always with brush outline",NULL,outlineAlways)) {outlineAlways = !outlineAlways; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Show layer shapes",NULL,currentCanvas->layerShapesOn)) {currentCanvas->layerShapesOn = !currentCanvas->layerShapesOn; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Show canvas darkened",NULL,showCanvasDarkened)) {showCanvasDarkened = !showCanvasDarkened; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Show grid",NULL,currentCanvas->gridOn)) {currentCanvas->gridOn = !currentCanvas->gridOn; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Show rulers",NULL,rulersOn)) {rulersOn = !rulersOn; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Show layer info",NULL,layerInfoOn)) {layerInfoOn = !layerInfoOn; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Transparency pattern fixed",NULL,transparencyFixed)) {transparencyFixed = !transparencyFixed; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Visible undo/redo",NULL,visibleUndo)) {visibleUndo = !visibleUndo; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Visible layer switch",NULL,visibleLayerSwitch)) {visibleLayerSwitch = !visibleLayerSwitch; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Animated fitting button",NULL,showSomethingToFitAnim)) {showSomethingToFitAnim = !showSomethingToFitAnim;}
          ImGui::Separator();
          if (ImGui::MenuItem("Show fields with same color",NULL,sameColorFieldsOn)) {sameColorFieldsOn = !sameColorFieldsOn; shouldUpdateAll = true;}
          if (sameColorFieldsOn) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),0x400000ff);
          ImGui::EndMenu();
        }
        if (sameColorFieldsOn) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),0x400000ff);
        ImGui::Separator();
        if (ImGui::BeginMenu("Color wheel appearance")) {
          if (ImGui::MenuItem("Vintage color wheel",NULL,alternativeColorWheel)) {alternativeColorWheel = !alternativeColorWheel;reGenColorWheel();}
          if (ImGui::MenuItem("Show skin tone range in hue",NULL,showSkinTone)) {showSkinTone = !showSkinTone;reGenColorWheel();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        int colorMixingMode = (subtractiveColors ? 2 : 0) + (subtractiveCMYK ? 1 : 0);
        if (ImGui::BeginMenu("Color transfer functions")) {
          if (ImGui::MenuItem("Clay color mixing (opacity)",NULL,colorMixingMode == 2)) {if (colorMixingMode != 2) colorMixingMode = 2; else colorMixingMode = 0; subtractiveCMYK = false; shouldUpdateAll = true;}
          if (ImGui::MenuItem("Glaze color mixing (opacity)",NULL,colorMixingMode == 3)) {if (colorMixingMode != 3) colorMixingMode = 3; else colorMixingMode = 0; shouldUpdateAll = true;}
          subtractiveColors = colorMixingMode & 2 ? true : false;
          subtractiveCMYK = colorMixingMode & 1 ? true : false;
          ImGui::EndMenu();
        }
        if (colorMixingMode != 0) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(), 0x400000ff);
        ImGui::Separator();
        if (ImGui::BeginMenu("Special")) {
          if (ImGui::MenuItem("Show only selected layer(s) selection",NULL,showOnlyActiveLayersSelection)) {showOnlyActiveLayersSelection = !showOnlyActiveLayersSelection; shouldUpdateAll = true;}
          if (ImGui::MenuItem("FastQuant/Quantize with luminance",NULL,fastQuantWithLuma)) {fastQuantWithLuma = !fastQuantWithLuma; shouldUpdateAll = true; updatePalette();}
          if (ImGui::MenuItem("Sort palette by luminance",NULL)) {sortPalette(palette); updatePalette(); shouldUpdateAll = true; showPalette = true;}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        bool lockedMouse = lockedMouseX||lockedMouseY||tilingOn;
        if (lockedMouse) ImGui::PushStyleColor(ImGuiCol_Text,(k2 & 1) ? ImVec4(1,0,0,1) : ImVec4(0.5,0,0,1));
        if (ImGui::MenuItem("Clear mouse lock and tiling",NULL,false,lockedMouse)) {lockedMouseX = false; lockedMouseY = false; tilingOn = false; if (tool == TOOL_TILING) switchTool(TOOL_NONE);}
        if (lockedMouse) ImGui::PopStyleColor();
        ImGui::EndMenu();
      }
      if (ImGui::BeginMenu("Filter")) {
        on = true;
        bool one = false;
        UNUSED(one);
        int count = 0;
        for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.selected || currentCanvas->layers[i]->state.active) {one = true; count++;}
        if (ImGui::BeginMenu("Paint")) {
          if (ImGui::MenuItem("Difference clouds",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterDifferenceClouds();}
          if (ImGui::MenuItem("Noise",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterNoise();}
          if (ImGui::MenuItem("Checkerboard",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogCheckerboard(true);}
          if (ImGui::MenuItem("Hatching",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogSchraffur(true);}
          if (ImGui::MenuItem("Letterbox",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogCache(true);}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Soften/Blur/Sharpen")) {
          if (ImGui::MenuItem("Blur",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogBlur(true);}
          if (ImGui::MenuItem("Antialiasing XBR2x (slow)",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterXBRAntialias();}
          if (ImGui::MenuItem("Strong soften",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterSoften();}
          if (ImGui::MenuItem("Alpha soften",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterAlphaSoften();}
          if (ImGui::MenuItem("Denoise",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterDenoise();}
          if (ImGui::MenuItem("Sharpen and grain",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterSharpen();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Advanced")) {
          if (ImGui::MenuItem("Keying/matte",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogKeying(true);}
          if (ImGui::MenuItem("Edge detect",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterMorphologicalEdgeDetect();}
          if (ImGui::MenuItem("Turn to glow",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogGlow(true);}
          if (ImGui::MenuItem("Pixelart inflate",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogPixelArtInflate(true);}
          if (ImGui::MenuItem("Clahe lighting",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogClahe(true);}
          if (ImGui::MenuItem("Displacement mapping",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogDisplacementMap(true);}
          if (ImGui::MenuItem("Hough lines",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogHoughLines(true);}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Color transfer")) {
          if (ImGui::MenuItem("Palette transfer",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogPaletteTransfer(true);}
          ImGui::Separator();
          if (ImGui::MenuItem("Histogram matching (brightness)",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogLoadSave(true,DIALOG_HISTOGRAMMATCH);}
          if (ImGui::MenuItem("Histogram light (colored)",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogLoadSave(true,DIALOG_HISTOGRAMMATCHINGCOLORED);}
          if (ImGui::MenuItem("Color transfer (monochrome)",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogLoadSave(true,DIALOG_COLORTRANSFER);}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Segmentation",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogSegmentation(true);}
        ImGui::Separator();
        if (ImGui::BeginMenu("Black & white")) {
          if (ImGui::MenuItem("OCR black & white",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterBlackWhiteOCR();}
          if (ImGui::MenuItem("Dithered black & white",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterBayerDither();}
          if (ImGui::MenuItem("Black & white curvyness",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogBlackAndWhiteCurves(true);}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Selection based")) {
          if (ImGui::MenuItem("Selection average color",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterSelectionAverageColor(currentCanvas->getActiveLayer(),false);}
          if (ImGui::MenuItem("Selection average color with light",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterSelectionAverageColor(currentCanvas->getActiveLayer(),true);}
          if (ImGui::MenuItem("Selection distance field",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterSelectionDistanceField(currentCanvas->getActiveLayer());}
          if (ImGui::MenuItem("Selection vertical gradient",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterSelectionVerticalGradient(currentCanvas->getActiveLayer());}
          if (ImGui::MenuItem("Patch alpha holes",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterFillAlphaHoles(currentCanvas->getActiveLayer(), true);}
          if (ImGui::MenuItem("Fill selected area by border",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterFillAlphaHoles(currentCanvas->getActiveLayer(), false);}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Layer styles")) {
          if (ImGui::MenuItem("Turn to outline",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogTurnToOutline(true);}
          if (ImGui::MenuItem("Turn to shadow",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterTurnToShadow();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Fun")) {
          if (ImGui::MenuItem("Fisheye",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogFisheye(true);}
          if (ImGui::MenuItem("Waterdrop",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogWaterdrop(true);}
          if (ImGui::MenuItem("Distortion",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogDistortion(true);}
          if (ImGui::MenuItem("Tile distortion",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogTileDistortion(true);}
          if (ImGui::MenuItem("Flat noise",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogFlatNoise(true);}
          if (ImGui::MenuItem("Glitter",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogNonMaximumSupressionPoints(true);}
          if (ImGui::MenuItem("Simple pastel",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {beforeUndoPoint(); filterPastelize(currentCanvas->getActiveLayer()); afterUndoPoint();}
          if (ImGui::MenuItem("Black white red",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {beforeUndoPoint(); filterBWR(currentCanvas->getActiveLayer()); afterUndoPoint();}
          if (ImGui::MenuItem("Green yellow white",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {beforeUndoPoint(); filterGYW(currentCanvas->getActiveLayer()); afterUndoPoint();}
          if (ImGui::MenuItem("Blue violet yellow white",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {beforeUndoPoint(); filterBVYW(currentCanvas->getActiveLayer()); afterUndoPoint();}
          if (ImGui::MenuItem("Blue red white",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {beforeUndoPoint(); filterBRW(currentCanvas->getActiveLayer()); afterUndoPoint();}
          if (ImGui::MenuItem("White paper paint",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {beforeUndoPoint(); filterWhitePaper(currentCanvas->getActiveLayer()); afterUndoPoint();}
          ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu("Artistic")) {
          if (ImGui::MenuItem("Sepia",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {filterSepia();}
          if (ImGui::MenuItem("Pixelate",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogPixelate(true);}
          if (ImGui::MenuItem("Halftone",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogHalftone(true);}
          if (ImGui::MenuItem("Sprinkled",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogSprinkled(true);}
          if (ImGui::MenuItem("Pointilyze",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogSprinkleBlackWhite(true);}
          if (ImGui::MenuItem("Comic",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogComic(true);}
          if (ImGui::MenuItem("Voronoi",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogVoronoi(true);}
          if (ImGui::MenuItem("Medianize",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogMedianize(true);}
          if (ImGui::MenuItem("Line shading",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogHatcherize(true);}
          if (ImGui::MenuItem("Emboss",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogEmboss(true);}
          if (ImGui::MenuItem("Quadtree",NULL,false,count==1&&(currentCanvas->getActiveLayer()!=NULL))) {dialogQuadtree(true);}
          ImGui::EndMenu();
        }
        ImGui::EndMenu();
      }
  
      bool hasUpdates = false;
      for (int i = 0; i < (int)canvas.size(); i++) {
        if (canvas[i]->hasUpdates()) {hasUpdates = true; break;}
      }
  
      if (ImGui::BeginMenu(combined(String(hasUpdates?".":"")+String("Pictures[")+String::fromInt((int)canvas.size()) + "]##MENUBARPICTURES").c_str())) {
        on = true;
        for (int i = 0; i < (int)canvas.size(); i++) {
          bool isIt = canvas[i] == currentCanvas;
          if (ImGui::MenuItem(combined(String(canvas[i]->hasUpdates()?".":" ")+String(canvas[i]->pictureName)+String("##MENUBARPICTURES")+String::fromInt(i)).c_str(),NULL,isIt)) {
            currentCanvas = canvas[i];
            shouldUpdateAll = true;
          } else {
            if (isIt) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),0x20808080);
          }
          showCanvasPreviewToolTip(canvas[i]);
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Delete picture")) {dialogDeletePicture(true);}
        if (ImGui::MenuItem("Picture info")) {dialogPictureInfo(true);}
        if (ImGui::MenuItem("Insert layers from other picture")) {dialogGetLayersFromPicture(true);}
        ImGui::EndMenu();
      } else {
        ImVec2 minB = ImGui::GetItemRectMin();
        ImVec2 maxB = ImGui::GetItemRectMax();
        maxB.x--;
        maxB.y--;
        static unsigned int lastMenuPicturesBlink = 0;
        if (lastMenuPicturesBlink != picturesBlink) {
          ImGui::GetWindowDrawList()->AddRectFilled(minB,maxB,0x60ffffff);
          lastMenuPicturesBlink = picturesBlink;
          tinyWait();
        }
      }
    }

    if (ImGui::BeginMenu("Help")) {
      if (ImGui::MenuItem("About")) {dialogAbout(true);}
      if (ImGui::MenuItem("Hotkeys")) {dialogHotkeys(true);}
      ImGui::Separator();
      if (ImGui::BeginMenu("Maybe worth to read")) {
        if (ImGui::MenuItem("If you are new")) {dialogNewHere(true);}
        if (ImGui::MenuItem("Flaws (e.g. memory consumption)")) {dialogFlaws(true);}
        if (ImGui::MenuItem("Puls4r game creation suite")) {dialogSuite(true);}
        if (ImGui::MenuItem("What's Wypa for?")) {dialogWhatFor(true);}
        ImGui::EndMenu();
      }
      ImGui::Separator();
      if (ImGui::MenuItem("Tiny documentation")) {dialogDocumentation(true);}
      ImGui::Separator();
      if (ImGui::MenuItem("Show tooltips",NULL,showToolTips,true)) {showToolTips = !showToolTips;}
      if (ImGui::MenuItem("Status window",NULL,debugWindowOn,true)) {debugWindowOn = !debugWindowOn;}
      on = true;
      ImGui::EndMenu();
    }
    ImGui::SameLine();
    horzSep();
    ImGui::SameLine();
    String timeDesc = timeDescString();
    if (((k2%10) < 1) && timeDesc.length()>3) {timeDesc[timeDesc.length()-3] = ' ';}
    ImVec2 cursorScreen = ImGui::GetCursorScreenPos();
    cursorScreen.x = (float)(main_window_xres - timeDesc.length()*7);
    ImGui::SetCursorScreenPos(cursorScreen);
    static bool clockMode = true;
    if (clockMode) {
      ImGui::Text("%s",timeDesc.c_str());  
    } else {
      unsigned int secs = (unsigned int)(glSeconds() - programStartTimeSeconds);
      ImGui::Text("%dh:%02dm%c%02ds on.",secs/60/60,(secs/60)%60,(k2%10)<1 ? ' ':':',secs % 60);
    } 
    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(0)) clockMode = !clockMode; else toolTip("Info: %s", extensiveTimeDescString().c_str());
    cursorScreen.x -= 7 + 3;
    ImGui::SameLine();
    ImGui::SetCursorScreenPos(cursorScreen);
    horzSep();

    cursorScreen.x = (float)(main_window_xres - timeDesc.length()*7 - 150 + 5);
    ImGui::SameLine();
    ImGui::SetCursorScreenPos(cursorScreen);
    ImGui::Text("Mouse rate");
    ImGui::SameLine();
    ImGui::PushItemWidth(50);
    ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(0.125,0.125,0.125,1));
    if (ImGui::SliderFloat("##DRAWMENUBARSLIDERMOUSE",&mouseSensitivity,1,5)) {
      if (mouseSensitivity < 1) mouseSensitivity = 1;
      if (mouseSensitivity > 5) mouseSensitivity = 5;
      setMouseSensitivity();
    } else toolTip("Mouse velocity");
    ImGui::PopStyleColor();
    ImGui::PopItemWidth();


    cursorScreen.x = (float)(main_window_xres - timeDesc.length()*7 - 150 - 110 - 20-3);
    ImGui::SameLine();
    ImGui::SetCursorScreenPos(cursorScreen);
    horzSep();
    ImGui::SameLine();
    cursorScreen.x += 3+3+2+2+1;
    ImGui::SetCursorScreenPos(cursorScreen);
    ImGui::Text("Zoom");
    ImGui::SameLine();
    ImGui::PushItemWidth(50);
    ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(0.125,0.125,0.125,1));
    float zoom = (float)(currentCanvas->control.zoom);
    if (ImGui::InputFloat("##DRAWMENUBARZOOM",&zoom,0,0,2)) {
      if (zoom < 0.01f) zoom = 0.01f;
      currentCanvas->control.zoomTo(currentCanvas,canvasPixelCenterX,canvasPixelCenterY,zoom);
    } else toolTip("Zoom of the complete picture");
    ImGui::PopStyleColor();
    ImGui::PopItemWidth();
    ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(0.125,0.125,0.125,1));
    ImGui::SameLine(); if (ImGui::Checkbox("##DRAWMENUBARFULLSCREEN",&fullScreen)) {} else toolTip("Black env.");
    ImGui::PopStyleColor();
    ImGui::EndMainMenuBar();
  }
  ImGui::PopStyleColor();
  ImGui::PopStyleColor();
  ImGui::PopStyleColor();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar();
  if (on) {
    disableNativeInput();
  }
}
