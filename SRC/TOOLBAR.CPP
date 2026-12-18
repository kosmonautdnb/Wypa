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
#include "TOOLBAR.HPP"
#include "IMGUI/IMGUI.H"
#include "MENUBAR.HPP"
#include "NAVIGTOR.HPP"
#include "CONFIG.HPP"
#include "SVG.HPP"
#include "DIALOGS.HPP"
#include "TOOLVIEW.HPP"
#include "LAYERS.HPP"
#include "TOOLS.HPP"
#include "COLORFLD.HPP"
#include "IMGUI/IMGUIGL.HPP"
#include <math.h>

int toolbar_width = 32;
int tool = TOOL_NONE;
int lastTool = TOOL_NONE;
bool fullScreen = false;

const char *toolNames[TOOL_COUNT] = {"No tool","Selection","Pencil","Paintbrush","Eraser","Magic wand","Move","Gradient","Pipette","Postprocessing","Fill","Line","Text","Measure","Tileset","Blur","Overlays","Modify","Tilemap","Mirror","Forms"};

int toolStates[TOOL_COUNT]; double toolHighlightDuration[TOOL_COUNT]; // just for fun

void initToolBar() {
  for (int i = 0; i < TOOL_COUNT; i++) {toolStates[i] = 0; toolHighlightDuration[i] = 0;}
}

void freeToolBar() {
}

void switchTool(int newTool) {
  lastTool = tool; tool = newTool;
}

bool imageButton(const char *svgName, const char *id, bool selected, bool hilighted, bool disabled) {
  SVG *svg = &svgs[svgName];
  ImGui::PushID(id);
  ImVec4 col = selected ? ImVec4(0.5,0.5,0.5,1) : ImVec4(1,1,1,1);
  bool ret = ImGui::ImageButton((ImTextureID)svg->glHandle,ImVec2((float)svg->w,(float)svg->h),ImVec2(0,0),ImVec2(1,1),0,col);
  if (hilighted) {
    ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),0x800000ff);
  }
  if (selected) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),0xc0ffffff);
  if (disabled) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),0x40000000);
  if (ImGui::IsItemHovered()) {
    ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),0x20000000);
  }
  ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),0x20000000);
  ImGui::PopID();
  return ret;
}

int noHighlight = 0;

bool toolBarButton(const char *svgName, int toolIndex) {
  bool highlighted = false;
  bool disabled = false;
  bool selected = toolIndex == tool;
  Layer *l = currentCanvas->getActiveLayer();
  if (l != NULL) {

    if (toolIndex == TOOL_MIRROR) {
      if (mirrorToolEnabled) highlighted = true;
    }

    if (toolIndex == TOOL_MAGIC) {
      if (l->colorTransform.useTransparentColor) highlighted = true;
      if (l->colorTransform.useColorTransform) highlighted = true;
      if (l->colorTransform.useLut) highlighted = true;
      if (l->colorTransform.usePosterize) highlighted = true;
      if (l->colorTransform.useThreshold) highlighted = true;
      if (l->colorTransform.useQuantization) highlighted = true;
    }

    if (toolIndex == TOOL_TEXT) {
      disabled = l->type != LAYERTYPE_TEXT;
    }

    if (l->type == LAYERTYPE_TILEMAP) {
      if (toolIndex == TOOL_TILEMAP || toolIndex == TOOL_MOVE || toolIndex == TOOL_MAGIC || toolIndex == TOOL_FILL || toolIndex == TOOL_SELECTION || toolIndex == TOOL_WAND) {
      } else {
        disabled = true;
      }
    } else if (toolIndex == TOOL_TILEMAP) disabled = true;

    if (l->type == LAYERTYPE_ADJUSTMENT) {
      if (toolIndex == TOOL_MOVE || toolIndex == TOOL_MAGIC) {
      } else {
        disabled = true;
      }
    }
  }
  if (currentCanvas->layers.size()==0) {disabled = true;}
  if (selected && disabled) {switchTool(TOOL_NONE);}

  bool ret = imageButton(svgName, combined(String("##TOOLBARBUTTONINDEXI")+String::fromInt(toolIndex)).c_str(), selected, highlighted, disabled);

  if ((unsigned int)toolIndex < (unsigned int)TOOL_COUNT) {
    bool mouseOver = ImGui::IsItemHovered();
    if (toolHighlightDuration[toolIndex] > 0) {
      int a = (int)(sin(toolHighlightDuration[toolIndex]*PI)*255.0); if (a > 255) a = 255;
      unsigned int col = 0x000000ff + (a<<24);
      ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),col);
      toolHighlightDuration[toolIndex] -= (double)timeDelta*1.0/0.25;
    }
    int state = (selected ? 1 : 0) + (highlighted ? 2 : 0) + (disabled ? 4 : 0) + (mouseOver ? 8 : 0);
    if (state != toolStates[toolIndex]) {
      if (noHighlight == 0) {
        if ((state & 4) != (toolStates[toolIndex] & 4)) toolHighlightDuration[toolIndex] = 1.0;
        if ((state & 8) != (toolStates[toolIndex] & 8)) {if (state & 8) {toolHighlightDuration[toolIndex] = 1.0;}}
      }
      toolStates[toolIndex] = state;
    }
  }

  if (ret && !disabled) {switchTool(toolIndex);}
  return ret;
}

void turnOnScreenSaver();

int additionalQuadHeight = 24;
void drawAdditionalQuad() {
  unsigned int col = getUIntColor(ImVec4(0.7f,0.7f,0.7f,1));
  unsigned int col2 = 0xff7c5b87;
  double aspect = 1.0/aspectRatio * main_window_xres / main_window_yres;
  for (int y = 0; y < additionalQuadHeight; y++) {
    for (int x = 0; x < toolbar_width; x++) {
      bool marked = x < y * aspect;
      glFrameBuffer[x+(y+glFrameBufferHeight-additionalQuadHeight)*glFrameBufferWidth] = marked ? col2 : col;
    }
  }
  static bool here = false;
  if (mouseY >= glFrameBufferHeight-additionalQuadHeight && mouseX < toolbar_width) {
    toolTip2("Click for screen saver");
    if (ImGui::IsMouseDown(0)) here = true;
    if (!ImGui::IsMouseDown(0) && here) {here = false; turnOnScreenSaver();}
  } else here = false;
}

void drawToolBar() {
  if (currentCanvas->layers.size()==0) {noHighlight = 3;}
  if (noHighlight > 0) noHighlight--;
  if (!fullScreen) {
    ImGui::SetNextWindowPos(ImVec2(0,(float)menuBar_height));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(0.7f,0.7f,0.7f,1));
    ImGui::Begin("TOOLBAR", NULL, ImVec2((float)toolbar_width,(float)(main_window_yres-menuBar_height-additionalQuadHeight)),1.0,FROZENWINDOW);
    toolBarButton("selectionTool",TOOL_SELECTION); toolTip("Selection tool");
    toolBarButton("moveTool",TOOL_MOVE); toolTip("Move tool");
    toolBarButton("wandTool",TOOL_WAND); toolTip("Magic wand tool");
    toolBarButton("pipetteTool",TOOL_PIPETTE); toolTip("Pipette tool");
    toolBarButton("pencilTool",TOOL_PENCIL); toolTip("Pencil tool");
    toolBarButton("paintBrushTool",TOOL_PAINTBRUSH); toolTip("Brush tool");
    toolBarButton("eraserTool",TOOL_ERASER); toolTip("Eraser tool");
    toolBarButton("fillTool",TOOL_FILL); toolTip("Fill tool");
    toolBarButton("lineTool",TOOL_LINE); toolTip("Line tool");
    toolBarButton("gradientTool",TOOL_GRADIENT); toolTip("Gradient tool");
    toolBarButton("textTool",TOOL_TEXT); toolTip("Text tool");
    toolBarButton("magicTool",TOOL_MAGIC); toolTip("Postprocessing tool");
    toolBarButton("blurTool",TOOL_BLUR); toolTip("Blur tool");
    toolBarButton("measureTool",TOOL_MEASURE); toolTip("Measure tool");
    toolBarButton("modifyTool",TOOL_MODIFY); toolTip("Modify tool");
    toolBarButton("tilingTool",TOOL_TILING); toolTip("Tileset tool");
    toolBarButton("tilemapTool",TOOL_TILEMAP); toolTip("Tilemap tool");
    toolBarButton("overlaysTool",TOOL_OVERLAYS); toolTip("Overlay tool");
    toolBarButton("mirrorTool",TOOL_MIRROR); toolTip("Mirror tool");
    toolBarButton("formsTool",TOOL_FORMS); toolTip("Forms tool");
    drawAdditionalQuad();
    ImGui::End();
    ImGui::PopStyleColor();
  }
  if (lastTool != tool) {toolChangeMessage(lastTool,tool); lastTool = tool;}
}
