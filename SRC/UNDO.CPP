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
#include "IMGUI/IMGUI.H"
#include "IMGUI/IMGUIGL.HPP"
#include "UNDO.HPP"
#include "LAYERS.HPP"
#include "CONFIG.HPP"
#include "SERIALZE.HPP"
#include "MENUBAR.HPP"

void tinyWait();

void initUndo() {
}

void freeUndo() {
  freeMergeLayerUndo();
}

bool isForcedUndoPoint = false;

void calcUndoStackByteCount();

Array<unsigned int> rleTemp;

class UndoPacket {
public:
  UndoPacket() {
    undoCanvas = NULL;
  }
  ~UndoPacket() {
    freeIt();
  }

  Array<Layer *> undoLayers;
  Canvas *undoCanvas;

  void addLayer(Layer *layer) {
    Layer *l2 = layer; int id = l2->id; 
    Layer *l = l2->clone(); reverseLastLayerIdCountUp(); l->id = id;
    memcpy(l->pixelStates,l2->pixelStates,l->width*l->height*sizeof(unsigned char)); // sorry (not cloned before)
    undoLayers.push_back(l);
  }

  void get() {
    freeIt();
    undoCanvas = currentCanvas;
    for (int i = 0; i < (int)undoCanvas->layers.size(); i++) {
      if (undoCanvas->layers[i]->state.active || undoCanvas->layers[i]->state.selected) {
        Layer *l = undoCanvas->layers[i];
        if (!locked(l,LOCK_UNDO)) {
          addLayer(l);
        }
      }
    }
  }

  void freeIt() {
    for (int i = 0; i < (int)undoLayers.size(); i++) {
      delete undoLayers[i];
    }
    undoLayers.clear();
  }

  bool doWeHaveTheUndoCanvas() {
    if (undoCanvas == NULL) return false;
    for (int i = 0; i < (int)canvas.size(); i++) if (canvas[i] == undoCanvas) return true;
    return false;
  }

  bool isLayerSame(Layer *a, Layer *b) {
    if (a->width != b->width) return false;
    if (a->height != b->height) return false;
    if (a->type != b->type) return false;
    if (a->mode != b->mode) return false;
    if (memcmp(a->pixels,b->pixels,a->width*a->height*sizeof(unsigned int))!=0) return false;
    for (int i = 0; i < a->width * a->height; i++) {
      unsigned char p = (unsigned char)((a->pixelStates[i] ^ b->pixelStates[i]) & (PIXELSTATE_SELECTED|PIXELSTATE_UPDATED|PIXELSTATE_OUTLINE|PIXELSTATE_GRID));
      if (p != 0) return false;
    }
    if (!a->colorTransform.isSame(&b->colorTransform)) return false; // be aware to add undoPoints "only at paint tool" use
    LayerAdditionalToolInfo ta = a->toolInfo;
    LayerAdditionalToolInfo tb = b->toolInfo;
    ta.tilingAnimTime = 0; tb.tilingAnimTime = 0;
    ta.tilingAnimFrame = 0; tb.tilingAnimFrame = 0;
    if (memcmp(&ta,&tb,sizeof(LayerAdditionalToolInfo))!=0) return false; // be aware to add undoPoints "only at paint tool" use
    if (memcmp(&a->transform,&b->transform,sizeof(TransformationState))!=0) return false; // be aware to add undoPoints "only at paint tool" use
    return true;
  }

  bool isSame(const UndoPacket &source) {
    if (undoLayers.size() != source.undoLayers.size()) return false;
    for (int i = 0; i < (int)undoLayers.size(); i++) {
      int foundSourceLayer = -1;
      for (int j = 0; j < (int)source.undoLayers.size(); j++) {
        if (source.undoLayers[j]->id == undoLayers[i]->id) {
          foundSourceLayer = j;
          break;
        }
      }
      if (foundSourceLayer < 0) return false;
      if (!isLayerSame(undoLayers[i],source.undoLayers[foundSourceLayer])) return false;
    }
    return true;
  }

  void tempDebugOutput() {
    initStatusBar();
    for (int i = 0; i < 100; i++) updateStatusBar();
  }

  unsigned char *getNoRle(int &byteCount) {
#define WRITEDWORDHERE(__a__) {dest[writePos] = (__a__); writePos++;}
    unsigned char *ret = new unsigned char[2*sizeof(unsigned int)];
    unsigned int *dest = (unsigned int *)ret; unsigned int writePos = 0;
    WRITEDWORDHERE(0x77665544)
    WRITEDWORDHERE(0xffffffff)
    byteCount += writePos*4;
    return ret;
  }
#undef WRITEDWORDHERE

  unsigned char *getRleFromDiff(void *a2, void *b2, int bytes, bool doRLE, int &byteCount) {
#define WRITEDWORDHERE(__a__) {if (writePos>=(int)data.size()) {data.resize(data.size()+ints); writeTo = &data[0];} writeTo[writePos] = (__a__); writePos++;}
    unsigned int *a = (unsigned int *)a2;
    unsigned int *b = (unsigned int *)b2;
    int ints = bytes / 4; // some elements are missing here
    Array<unsigned int> &data = rleTemp; data.resize(ints); unsigned int *writeTo = &data[0]; int writePos = 0;
    bool inColorData = true; int pixelCount = 0;
    WRITEDWORDHERE(0x77665544)
    if (doRLE) {
      int writePosBefore = writePos;
      for (int i = 0; i < ints; i++) {
        bool inColorDataHere = a[i] != b[i];
        if (inColorDataHere != inColorData) {
          WRITEDWORDHERE(pixelCount);
          if (inColorData) {
            for (int j = i-pixelCount; j < i; j++) WRITEDWORDHERE(a[j]);
          }
          inColorData = inColorDataHere;
          pixelCount = 0;
        } 
        pixelCount++;
      }
      if (writePos * 4 > bytes) {
        inColorData = true;
        writePos = writePosBefore;
        pixelCount = ints;
      }
    } else {
      pixelCount = ints;
    }
    WRITEDWORDHERE(pixelCount);
    if (inColorData) {
      for (int j = ints-pixelCount; j < ints; j++) WRITEDWORDHERE(a[j]);
    }
    WRITEDWORDHERE(0xffffffff);
    unsigned char *ret = new unsigned char[writePos*4];
    byteCount += writePos*4;
    memcpy(ret,&data[0],writePos*4);
    return ret;
#undef WRITEDWORDHERE
  }

  void unpackRleStream(void *dest, unsigned char *rle, unsigned char *pixelStates = NULL) {
    unsigned int *read = (unsigned int *)rle;
    unsigned int *write = (unsigned int *)dest;
    read++; // kennung
    bool inColorData = true; unsigned int pixelCount = 0;
    while((pixelCount=*read)!=0xffffffff) {
      read++;
      if (inColorData) {
        for (int i = 0; i < (int)pixelCount; i++) {
          *write++ = *read++;
          if (pixelStates != NULL && visibleUndo) *pixelStates++ |= PIXELSTATE_OUTLINE;
        }
      } else {
        write += pixelCount;
        if (pixelStates != NULL) pixelStates += pixelCount;
      }
      inColorData = !inColorData;
    }
    if (pixelStates != NULL) clearOutlineAfterNextPaint = true;
  }

  void generateDeltas(Layer *dest, Layer *source) {
    // source is undopacket "before"
    // dest is current undopacket
    dest->undoData.width_forward = dest->width;
    dest->undoData.height_forward = dest->height;
    dest->undoData.width_backward = source->width;
    dest->undoData.height_backward = source->height;
    bool doRLE = true;
    if (dest->width != source->width || dest->height != source->height) doRLE = false;

    int lastUndoPixels = source->undoData.updatePixelsCountOfLastUndo;
    int lastUndoPixelStates = source->undoData.updatePixelStatesCountOfLastUndo;

    bool needsFullSourcePixels = (int)source->undoData.updatePixelsCount != (int)lastUndoPixels && (lastUndoPixels >= 0);
    bool needsFullSourcePixelStates = (int)source->undoData.updatePixelStatesCount != (int)lastUndoPixelStates && (lastUndoPixelStates >= 0);

    if (isForcedUndoPoint) {
      needsFullSourcePixels = true;
      needsFullSourcePixelStates = true;
    }

    bool emptyPixels = source->undoData.updatePixelsCount == dest->undoData.updatePixelsCount;
    bool emptyPixelStates = source->undoData.updatePixelStatesCount == dest->undoData.updatePixelStatesCount;

    //if (needsFullSourcePixels) {tempDebugOutput();}
    //if (needsFullSourcePixelStates) {tempDebugOutput();}

    int byteCount = 0;
    dest->undoData.freeIt();
    dest->undoData.rleDataPixels_forward = emptyPixels ? getNoRle(byteCount) : getRleFromDiff(dest->pixels,source->pixels,dest->width*dest->height*sizeof(unsigned int),doRLE,byteCount);
    dest->undoData.rleDataPixelStates_forward = emptyPixelStates ? getNoRle(byteCount) : getRleFromDiff(dest->pixelStates,source->pixelStates,dest->width*dest->height*sizeof(unsigned char),doRLE,byteCount);
    dest->undoData.rleDataPixels_backward = emptyPixels&&(!needsFullSourcePixels) ? getNoRle(byteCount) : getRleFromDiff(source->pixels,dest->pixels,source->width*source->height*sizeof(unsigned int),doRLE&&(!needsFullSourcePixels),byteCount);
    dest->undoData.rleDataPixelStates_backward = emptyPixelStates&&(!needsFullSourcePixels) ? getNoRle(byteCount) : getRleFromDiff(source->pixelStates,dest->pixelStates,source->width*source->height*sizeof(unsigned char),doRLE&&(!needsFullSourcePixelStates),byteCount);
    dest->undoData.completeByteCount = byteCount;
  }

  int byteCount() {
    int ret = 0;
    for (int i = 0; i < (int)undoLayers.size(); i++) {
      ret += undoLayers[i]->byteCount();
    }
    return ret;
  }

  void deltaPackFrom(const UndoPacket &source) {
    for (int i = 0; i < (int)undoLayers.size(); i++) {
      int foundSourceLayer = -1;
      for (int j = 0; j < (int)source.undoLayers.size(); j++) {
        if (source.undoLayers[j]->id == undoLayers[i]->id) {
          foundSourceLayer = j;
          break;
        }
      }
      if (foundSourceLayer < 0) {
        delete undoLayers[i]; undoLayers.erase(i,1);
        i--;
        continue;
      }
      bool hasChanged = !isLayerSame(undoLayers[i],source.undoLayers[foundSourceLayer]);
      if ((!hasChanged)&&(!isForcedUndoPoint)) {
        delete undoLayers[i]; undoLayers.erase(i,1);
        i--;
        continue;
      }
      Layer *before = source.undoLayers[foundSourceLayer]; before = before->clone(); reverseLastLayerIdCountUp(); before->invalidateContent();
      generateDeltas(undoLayers[i],source.undoLayers[foundSourceLayer]);
      undoLayers[i]->undoData.undoLayer = before;
      undoLayers[i]->invalidateContent();
    }
    calcUndoStackByteCount();
  }

  void apply(bool forward) {
    if (!doWeHaveTheUndoCanvas()) return;
    for (int i = 0; i < (int)undoLayers.size(); i++) {
      int foundLayer = -1;
      for (int j = 0; j < (int)undoCanvas->layers.size(); j++) {
        if (undoCanvas->layers[j]->id == undoLayers[i]->id) {
          foundLayer = j;
          break;
        }
      }
      if (foundLayer < 0) continue;
      Layer *source = undoLayers[i];
      Layer *dest = undoCanvas->layers[foundLayer];

      if (!forward)
      {
        // undo
        if (source->undoData.undoLayer != NULL) {
          int newWidth = source->undoData.width_backward;
          int newHeight = source->undoData.height_backward;
          if (newHeight != dest->height || newWidth != dest->width) {
            dest->init(newWidth,newHeight);
          }
          unpackRleStream(dest->pixelStates, source->undoData.rleDataPixelStates_backward);
          unpackRleStream(dest->pixels, source->undoData.rleDataPixels_backward, dest->pixelStates); if (visibleUndo) {dest->hasOutline = true; blitOutlineSolidOneFrame = true; tinyWait();}
          dest->undoData.signWith(&source->undoData.undoLayer->undoData);
          Array<float> *lutBefore = dest->colorTransform.lut; dest->colorTransform = source->undoData.undoLayer->colorTransform; if (lutBefore != dest->colorTransform.lut) dest->colorTransform.lut = NULL; // just for safety
          dest->transform = source->undoData.undoLayer->transform;
          dest->toolInfo = source->undoData.undoLayer->toolInfo;
          dest->state = source->undoData.undoLayer->state;
          dest->type = source->undoData.undoLayer->type;
          dest->mode = source->undoData.undoLayer->mode;
        }
      } else {
        // redo
        int newWidth = source->undoData.width_forward;
        int newHeight = source->undoData.height_forward;
        if (newHeight != dest->height || newWidth != dest->width) {
          dest->init(newWidth,newHeight);
        }
        unpackRleStream(dest->pixelStates, source->undoData.rleDataPixelStates_forward);
        unpackRleStream(dest->pixels, source->undoData.rleDataPixels_forward, dest->pixelStates); if (visibleUndo) {dest->hasOutline = true; blitOutlineSolidOneFrame = true; tinyWait();}
        dest->undoData.signWith(&source->undoData);
        Array<float> *lutBefore = dest->colorTransform.lut; dest->colorTransform = source->colorTransform; if (lutBefore != dest->colorTransform.lut) dest->colorTransform.lut = NULL; // just for safety
        dest->transform = source->transform;
        dest->toolInfo = source->toolInfo;
        dest->state = source->state;
        dest->type = source->type;
        dest->mode = source->mode;
      }
    }
    shouldUpdateAll = true;
  }

  void signSourceLayersAfterUndoPoint() {
    if (!doWeHaveTheUndoCanvas()) return;
    for (int i = 0; i < (int)undoLayers.size(); i++) {
      int foundLayer = -1;
      for (int j = 0; j < (int)undoCanvas->layers.size(); j++) {
        if (undoCanvas->layers[j]->id == undoLayers[i]->id) {
          foundLayer = j;
          break;
        }
      }
      if (foundLayer >= 0) undoCanvas->layers[foundLayer]->undoData.signUndo();
    }
  }

  void signSave() {
    if (!doWeHaveTheUndoCanvas()) return;
    if (currentCanvas->layers.empty()) return;
    Layer *l = currentCanvas->layers[0];
    for (int i = 0; i < (int)undoLayers.size(); i++) {
      undoLayers[i]->undoData.updatePixelsCountOfLastSave = l->undoData.updatePixelsCountOfLastSave;
      undoLayers[i]->undoData.updatePixelStatesCountOfLastSave = l->undoData.updatePixelStatesCountOfLastSave;
      if (undoLayers[i]->undoData.undoLayer != NULL) {
        undoLayers[i]->undoData.undoLayer->undoData.updatePixelsCountOfLastSave = l->undoData.updatePixelsCountOfLastSave;
        undoLayers[i]->undoData.undoLayer->undoData.updatePixelStatesCountOfLastSave = l->undoData.updatePixelStatesCountOfLastSave;
      }
    }
  }
};

UndoPacket packetBeforeUndo;
Array<UndoPacket *> undoStages;

int undoStackBytes = 0;
void calcUndoStackByteCount() {
  undoStackBytes = 0;
  for (int i = 0; i < (int)undoStages.size(); i++) {
    undoStackBytes += undoStages[i]->byteCount();
  }
  undoStackBytes += packetBeforeUndo.byteCount();
  undoStackBytes += (int)rleTemp.allocatedSize * sizeof(unsigned int);
}

int availableUndos = 0;
int availableRedos = 0;
bool visibleUndo = true;

void beforeUndoPoint() {
  if (useUndo) {
    packetBeforeUndo.get();
  }
  freeMergeLayerUndo();
}

void afterUndoPoint() {
  if (useUndo) {
    UndoPacket *packetAfterUndo = new UndoPacket();
    packetAfterUndo->get();
    if (packetAfterUndo->isSame(packetBeforeUndo) && (!isForcedUndoPoint)) {
      delete packetAfterUndo;
    } else {
      undoBlink++;
      for (int i2 = (int)undoStages.size()-availableUndos-1; i2 >= 0 ; i2--) {
        if (!undoStages.empty()) {
          delete undoStages.back();
          undoStages.resize(undoStages.size()-1);
        }
      }
      availableRedos = 0;
      packetAfterUndo->deltaPackFrom(packetBeforeUndo);
      packetAfterUndo->signSourceLayersAfterUndoPoint();
      undoStages.push_back(packetAfterUndo);
      if (undoStages.size()>undoStageCount) {
        delete undoStages[0];
        undoStages.erase(0,1);
      }
      availableUndos = (int)undoStages.size();
    }
  }
}

void forceUndoPoint() {
  if (useUndo) {
    beforeUndoPoint();
    isForcedUndoPoint = true;
    afterUndoPoint();
    isForcedUndoPoint = false;
  }
}

void signSaveForUndo() {
  packetBeforeUndo.signSave();
  for (int i = 0; i < (int)undoStages.size(); i++) undoStages[i]->signSave();
}

void clearUndos() {
  undoBlink++;
  for (int i = 0; i < (int)undoStages.size(); i++) {
    delete undoStages[i];
  }
  undoStages.clear();
  availableRedos = 0;
  availableUndos = 0;
}

void undo() {
  if (useUndo) {
    if (hasMergeLayerUndo()) {
      bool k = isMergeOrDeleteLayerUndo;
      doMergeLayerUndo(); // unmerge / undelete (undelete should not be immediately followed by an undo)
      isMergeOrDeleteLayerUndo = true;
      if (!k) return;
    }
    if (undoStages.size()>0) {
      if (availableRedos > (int)undoStages.size()) return;
      UndoPacket *a = undoStages[undoStages.size()-1-availableRedos];
      if (a->undoCanvas != currentCanvas) picturesBlink++;
      a->apply(false);
      availableRedos++;
      if (availableRedos > (int)undoStages.size()) availableRedos = (int)undoStages.size();
      availableUndos = (int)undoStages.size() - availableRedos;
    }
  }
}

void redo() {
  if (useUndo) {
    if (undoStages.size()>0) {
      availableUndos++;
      if (availableUndos > (int)undoStages.size()) availableUndos = (int)undoStages.size();
      availableRedos = (int)undoStages.size() - availableUndos;
      if (availableRedos > (int)undoStages.size()) return;
      UndoPacket *a = undoStages[undoStages.size()-1-availableRedos];
      if (a->undoCanvas != currentCanvas) picturesBlink++;
      a->apply(true);
    }
  }
}

void revertToBeforeUndoPoint() {
  if (useUndo) {
    UndoPacket *p = &packetBeforeUndo;
    Canvas *c = p->undoCanvas;
    bool valid = false; for (int j = 0; j < (int)canvas.size(); j++) {if (canvas[j] == c) {valid = true; break;}}
    if (!valid) return;
    for (int i = 0; i < (int)p->undoLayers.size(); i++) {
      Layer *source = p->undoLayers[i];
      for (int j = 0; j < (int)c->layers.size(); j++) {
        Layer *dest = c->layers[j];
        if (dest->id == source->id) {
          int newWidth = source->width;
          int newHeight = source->height;
          if (newHeight != dest->height || newWidth != dest->width) {
            dest->init(newWidth,newHeight);
          }
          memcpy(dest->pixelStates, source->pixelStates, dest->width*dest->height*sizeof(unsigned char));
          memcpy(dest->pixels, source->pixels, dest->width*dest->height*sizeof(unsigned int));
          dest->colorTransform = source->colorTransform;
          dest->transform = source->transform;
          dest->toolInfo = source->toolInfo;
          dest->state = source->state;
          dest->type = source->type;
          dest->mode = source->mode;
          break;
        }
      }
    }
  }
}

class MergeLayerUndo {
public:
  MergeLayerUndo() : idAbove(0) , layer(NULL), canvas(NULL) {;}
  unsigned int idAbove;
  Layer *layer;
  Canvas *canvas;
};

Array<MergeLayerUndo> mergeLayerUndo;
bool isMergeOrDeleteLayerUndo = true;

void freeMergeLayerUndo() {
  for (int i = 0; i < (int)mergeLayerUndo.size(); i++) if (mergeLayerUndo[i].layer != NULL) {delete mergeLayerUndo[i].layer; mergeLayerUndo[i].layer = NULL;}
  mergeLayerUndo.clear();
  isMergeOrDeleteLayerUndo = true;
}

void addMergeLayerUndo(class Layer *layer, unsigned int layerIdAbove) {
  if (!useUndo) {
    if (layer != NULL) {delete layer; layer = NULL;}
  } else {
    MergeLayerUndo k;
    k.idAbove = layerIdAbove;
    k.layer = layer;
    k.canvas = currentCanvas;
    mergeLayerUndo.push_back(k);
  }
}

bool hasMergeLayerUndo() {
  return !mergeLayerUndo.empty();
}

void doMergeLayerUndo() {
  bool atleastOne = true;
  while(atleastOne) {
    atleastOne = false;
    for (int i = 0; i < (int)mergeLayerUndo.size(); i++) {
      MergeLayerUndo *m = &mergeLayerUndo[i];
      if (m->canvas != currentCanvas) continue;
      bool found = false;
      for (int j = 0; j < (int)currentCanvas->layers.size(); j++) {
        Layer *l = currentCanvas->layers[j];
        if (l->id == m->idAbove) {
          currentCanvas->layers.insert(m->layer,j+1);
          mergeLayerUndo.erase(i,1); // destroys *m
          atleastOne = true; found = true; shouldUpdateAll = true;
          break;
        } else {
          if (m->idAbove == 0 && j == 0) {
            currentCanvas->layers.insert(m->layer,0);
            mergeLayerUndo.erase(i,1); // destroys *m
            atleastOne = true; found = true; shouldUpdateAll = true;
            break;
          }
        }
      }
      if (found) break; // because of destroys *m
    }
    if (atleastOne) {
      for (int j = 0; j < (int)currentCanvas->layers.size(); j++) currentCanvas->layers[j]->state.active = false; // needed
    }
  }
  freeMergeLayerUndo();
}
