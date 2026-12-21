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
#ifndef __TOOLS_HPP__
#define __TOOLS_HPP__

#include "STL/GL.H"
#include "STL/ARRAY.HPP"
#include "STL/VECTOR.HPP"
#include <string.h>
#include <stdio.h>

void drawText(float scale, int xp, int yp, const char *text, uint32_t color, float anchorX, float anchorY);

enum BRUSHINSTANCE {
  BRUSHINSTANCE_PAINT = 0,
  BRUSHINSTANCE_SELECT = 1,
  BRUSHINSTANCE_EDIT = 2,
  BRUSHINSTANCE_COUNT = 3
};

class BrushInstance {
public:
  BrushInstance() {
    isPencil = false;
    pixelWidth = 0;
    pixelHeight = 0;
    glHandle = 0;
    followedRotation = 0;
  }
  ~BrushInstance() {
    if (glHandle != 0) {glDeleteTextures(1,&glHandle); glHandle = 0;}
  }
  float followedRotation;
  int pixelWidth;
  int pixelHeight;
  bool isPencil;
  unsigned int glHandle;
  Array<float> values;
  void resize(class Brush *base, double newPixelWidth, double newPixelHeight);
  void update(class Brush *base);
  void updateGLHandle(class Brush *base);
};

#define BRUSHNAMEMAX 16
#define BRUSHDISTANCEFIELDSIZE 128

class Brush {
public:
  Brush() {
    size = 64;
    pressure = 1;
    softness = 1;
    edginess = 0;
    ovality = 0;
    aspect = 1;
    rotation = 0;
    randomX = 0;
    randomY = 0;
    opacity = 1;
    rate = 1;
    isDistanceField = false;
    distanceField = NULL;
    followRotation = false;
    static int counter = 0; counter++; counter &= 1023;
    sprintf(name,"Brush %d",counter);
    memset(instances,0,sizeof(instances));
  }
  ~Brush() {
    for (int i = 0; i < BRUSHINSTANCE_COUNT; i++) if (instances[i] != NULL) {delete instances[i]; instances[i] = NULL;}
    if (distanceField != NULL) {delete[] distanceField; distanceField = NULL;}
  }
  BrushInstance *getCreateInstance(int brushInstance, int w, int h, bool pencil);
  void freeInstance(int brushInstance);
  BrushInstance * instances[BRUSHINSTANCE_COUNT];
  char name[BRUSHNAMEMAX];
  bool isDistanceField;
  float *distanceField;
  float size;
  float pressure;
  float softness;
  float edginess;
  float ovality;
  float aspect;
  float rotation;
  float randomX;
  float randomY;
  float opacity;
  float rate;
  bool followRotation;
  void update();
  double pixelWidth();
  double pixelHeight();
};
#define FIXFORBUGINOLDERVERSIONS1 (4) // earlier versions of Wypa had a faulty encodeBase64
#define S_BRUSH(__name__,__o__)\
  S_OBJECT_OPEN(__name__);\
  S_NAME("name",(__o__)->name,BRUSHNAMEMAX);\
  S_BOOL("isDistanceField",(__o__)->isDistanceField);\
  if ((__o__)->isDistanceField)\
  {\
    if ((!save)&&(__o__)->distanceField==NULL) (__o__)->distanceField = new float[BRUSHDISTANCEFIELDSIZE*BRUSHDISTANCEFIELDSIZE+FIXFORBUGINOLDERVERSIONS1];\
    if ((__o__)->distanceField != NULL) S_BASE64("distanceField",(__o__)->distanceField,BRUSHDISTANCEFIELDSIZE*BRUSHDISTANCEFIELDSIZE*sizeof(float));\
  }\
  S_FLOAT("size",(__o__)->size);\
  S_FLOAT("pressure",(__o__)->pressure);\
  S_FLOAT("softness",(__o__)->softness);\
  S_FLOAT("edginess",(__o__)->edginess);\
  S_FLOAT("ovality",(__o__)->ovality);\
  S_FLOAT("aspect",(__o__)->aspect);\
  S_FLOAT("rotation",(__o__)->rotation);\
  S_FLOAT("randomX",(__o__)->randomX);\
  S_FLOAT("randomY",(__o__)->randomY);\
  S_FLOAT("opacity",(__o__)->opacity);\
  S_FLOAT("rate",(__o__)->rate);\
  S_BOOL("followRotation",(__o__)->followRotation);\
  S_OBJECT_CLOSE();

void scanSampleDistanceField(class Brush *brush, const class RGBAImage &image);

enum PAINTMODES {
  PAINTMODE_NORMAL = 0,
  PAINTMODE_SCREEN = 1,
  PAINTMODE_ADD = 2,
  PAINTMODE_SUB = 3,
  PAINTMODE_MUL = 4,
  PAINTMODE_MUL2X = 5,
  PAINTMODE_MAX = 6,
  PAINTMODE_MIN = 7,
  PAINTMODE_COLOR = 8,
  PAINTMODE_LUMINANCE = 9,
  PAINTMODE_SOFTLIGHT = 10,
  PAINTMODE_HARDLIGHT = 11,
  PAINTMODE_LINEARLIGHT = 12,
  PAINTMODE_PINLIGHT = 13,
  PAINTMODE_DIFFERENCE = 14,
  PAINTMODE_ADDSUB = 15,
  PAINTMODE_OVERLAY = 16,
  PAINTMODE_LINEARBURN = 17,
  PAINTMODE_COLORBURN = 18,
  PAINTMODE_COLORDODGE = 19,
  PAINTMODE_COPY = 20,
  PAINTMODE_QUADRATIC = 21,
  PAINTMODE_DISSOLVE = 22,
  PAINTMODE_DARKER = 23,
  PAINTMODE_LIGHTER = 24,
  PAINTMODE_DIVIDE = 25,
  PAINTMODE_COUNT = 26
};
extern const char *paintModeNames[PAINTMODE_COUNT];
extern const char *paintModeNamesFull[PAINTMODE_COUNT];

extern Array<Brush *> brushes;
extern int currentBrush;
extern bool hardEraser;
extern int paintMode;
extern bool outlineAlways;

extern bool subtractiveColors;
extern bool subtractiveCMYK;
void toCMYK_(float &r, float &g, float &b, float &k);
void fromCMYK_(float &c, float &m, float &y, float &k);
void toRYB_(float &r, float &g, float &b);
void fromRYB_(float &r, float &y, float &b);
unsigned int getPaintModeColor_(unsigned int background, unsigned int color, int mode, float alpha, bool premul);
unsigned int applyPixel_(unsigned int col, float alpha);

class GradientElement {
public:
  GradientElement() {
    static int counter = 0; counter++; counter &= 65535;
    id = counter;
    color = 0xff000000;
    position = 0;
    isStep = false;
  }
  ~GradientElement() {
  }
  unsigned int id;
  unsigned int color;
  bool isStep;
  float position;
};

class Gradient {
public:
  Gradient() {
    positionMin = 0;
    positionMax = 0;
    lastAccessPoint = 0;
    inverted = false;
    doubleSided = false;
    round = false;
  }
  ~Gradient() {
  }
  int lastAccessPoint;
  float positionMin;
  float positionMax;
  unsigned int getColor(float between0And1);
  unsigned int getColor2D(float dx,float dy);
  bool inverted;
  bool doubleSided;
  bool round;
  void sort();
  void update();
  Array<GradientElement> elements;
};

extern Gradient gradient;

extern bool proportionalResize;
extern double proportionalResizeAspect;

extern double wandAlphaDistance;
extern double wandColorDistance;
extern bool wandByNeighbors;
extern bool wandLayerOn;

extern bool pipetteFromLayer;
extern bool pipetteWithColorTransform;

extern double fillColorDistance;
extern int fillMode;

enum SELECTIONTOOL {
  SELECTIONTOOL_RECTANGLE,
  SELECTIONTOOL_ELLIPSE,
  SELECTIONTOOL_LASSO,
  SELECTIONTOOL_POLYGON
};

extern int selectionTool;
extern bool selectionProportional;
extern double toolW,toolH;

extern float lineWidth;
extern bool lineCap;
extern bool lineAntialiasing;

extern bool toolOutline;

extern bool lockedMouseX;
extern bool lockedMouseY;
extern int lockedMousePosX;
extern int lockedMousePosY;

extern bool tilingOn;

extern double measureCX0;
extern double measureCY0;
extern double measureLX0;
extern double measureLY0;
extern double measureCX1;
extern double measureCY1;
extern double measureLX1;
extern double measureLY1;

extern int blurCircleSize;
extern int dragIntensity;

extern Array<Vector> modifyPointsSource;
extern Array<Vector> modifyPointsDest;
extern Array<unsigned int> modifyTriangles;
extern int selectedModifyPoint;
extern bool modifyMode;
extern bool modifyClearBackground;
extern bool modifyFiltered;
extern bool modifyOutlined;
extern bool modifyPerspective;
void createModifyTriangles();
void bakeModify(bool justCreateSelection, bool createNewLayer);

extern bool mirrorToolEnabled;
extern bool mirrorToolSideA;
extern float mirrorToolAngle;
extern Vector mirrorToolPoint;

extern Array<unsigned short> quantization;
void reCreateQuantization();
extern bool fastQuantWithLuma;

extern bool rulersOn;
extern bool layerInfoOn;

class WatershedPoint {
public:
  WatershedPoint() : label(0), x(0), y(0), selection(0) {;}
  unsigned int label;
  double x,y;
  bool selection;
};

extern bool watershed;
extern int watershedSelectedPoint;
extern bool watershedSelectionInside;
extern bool watershedSelectionOutside;
extern Array<WatershedPoint> watershedPoints;

void selectByColor(class Layer *l, unsigned int color);
unsigned int paintOnAlpha_(unsigned int background, unsigned int foreground, bool premul);
void beforePaintOnAlpha(class Layer *l);
void afterPaintOnAlpha(class Layer *l2);

class FormPoint {
public:
  FormPoint() : x(0), y(0) {memset(bezierX,0,sizeof(bezierX)); memset(bezierY,0,sizeof(bezierY));}
  double x,y;
  double bezierX[2],bezierY[2];
};
extern bool formClosed;
extern bool formCVEdit;
extern bool formAutoselect;
extern bool formUpdateAutoselect;
extern int selectedFormPoint;
extern Array<FormPoint> forms;
enum FORM_TYPE {
  FORM_LINES = 0,
  FORM_SELECTION = 1,
  FORM_FILLED = 2,
};
void bakeFormsIntoLayer(class Layer *l, int formType);

bool isPaintAreaActive();

void initTools();
void freeTools();

void useTool();
void toolCanvasStuff();

enum BLURTOOL {
  BLURTOOL_NONE = 0,
  BLURTOOL_BLUR = 1,
  BLURTOOL_ANTIALIAS = 2,
  BLURTOOL_MEDIAN = 3,
  BLURTOOL_PULL = 4,
  BLURTOOL_COLORBLUR = 5,
  BLURTOOL_ALPHABLUR = 6
};
extern int blurTool;
extern bool alphaBlurPremul;

void doFXAA(unsigned int *sourceBuffer, const int width, const int height, unsigned char *maskBuffer, unsigned char mask);
void paintSelection(float opacity);

#define S_TOOLS_CPP()\
  S_INT("currentBrush",currentBrush);\
  zipGradient(gradient,save);\
  S_INT("blurTool",blurTool);\
  S_INT("blurCircleSize",blurCircleSize);\
  S_DOUBLE("wandAlphaDistance",wandAlphaDistance);\
  S_DOUBLE("wandColorDistance",wandColorDistance);\
  S_BOOL("wandByNeighbors",wandByNeighbors);\
  S_BOOL("pipetteFromLayer",pipetteFromLayer);\
  S_BOOL("pipetteWithColorTransform",pipetteWithColorTransform);\
  S_BOOL("hardEraser",hardEraser);\
  S_DOUBLE("fillColorDistance",fillColorDistance);\
  S_INT("selectionTool",selectionTool);\
  S_BOOL("selectionProportional",selectionProportional);\
  S_FLOAT("lineWidth",lineWidth);\
  S_BOOL("lineCap",lineCap);\
  S_BOOL("lineAntialiasing",lineAntialiasing);\
  S_BOOL("toolOutline",toolOutline);\
  S_BOOL("fastQuantWithLuma",fastQuantWithLuma);\
  S_BOOL("mirrorToolEnabled",mirrorToolEnabled);\
  S_BOOL("mirrorToolSideA",mirrorToolSideA);\
  S_FLOAT("mirrorToolAngle",mirrorToolAngle);\
  S_VECTOR("mirrorToolPoint",mirrorToolPoint);

#endif //__TOOLS_HPP__
