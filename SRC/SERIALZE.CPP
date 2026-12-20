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
#include "SERIALZE.HPP"
#include "LAYERS.HPP"
#include "COLORFLD.HPP"
#include "CONFIG.HPP"
#include "STL/IMAGE.HPP"
#include "STL/ARRAY.HPP"
#include "STL/DOS.HPP"
#include "STL/PSDIMAGE.HPP"
#include "TOOLVIEW.HPP"
#include "TOOLS.HPP"
#include "STL/NANOSVG.HPP"
#include "STL/NSVGRAST.HPP"
#include "DIALOGS.HPP"
#include "STL/PARSON.HPP"
#include "STL/JSONWRT.HPP"
#include "STL/MINIZ.HPP"
#include "STL/MD5.HPP"
#include "UNDO.HPP"
#include "LAYERV.HPP"
#include "MENUBAR.HPP"
#include "NAVIGTOR.HPP"
#include "TOOLBAR.HPP"
#include "TOOLVIEW.HPP"
#include "UNDO.HPP"
#include "STL/HASHMAP.HPP"
#include "TEXT.HPP"
#include "HOTKEYS.HPP"
#include "FILTER.HPP"
#include "GALLERY.HPP"
#include "STL/UTF8.HPP"
#include <math.h>
#define __PCXLBMLOAD_IMPLEMENTATION__
#define __PCXLBMLOAD_MALLOCINSTEADOFNEW__
#include "STL/PCXLBML.HPP"
#include "STL/STBIMGWR.HPP"


#define RGBAIMAGEFROMFILE(__image__,__path__,__fileName__) String fullFileName = String(__path__) + String(__fileName__); Array<unsigned char> arr; getFileArray(&arr,fullFileName); RGBAImage __image__ = arr.empty() ? RGBAImage() : RGBAImage::fromMemory(&(arr[0]), (unsigned int)arr.size());

#define LONGFILENAME(__str__) (longFileNames ? longFileName(__str__) : unixFileName(__str__))
#define SHORTFILENAME(__str__) (longFileNames ? shortFileName(__str__) : unixFileName(__str__))
bool longFileNames = false;
char longFileNameBuffer[MAX_LFN_PATH];

void loadedSomething() {
  if (tool == TOOL_TILING) {lastTool = TOOL_NONE;}
}

void savedSomething() {
}

String fromLocalFileName(const String &str) {
  String ret = unixFileName(str);
  if (ret.startsWith("./")) ret = appFolder + ret.substr(2);
  return ret;
}

String toLocalFileName(const String &str) {
  String ret = unixFileName(str);
  if (ret.startsWith(appFolder)) ret = String("./") + ret.substr(appFolder.length());
  return ret;
}

#ifdef __DJGPP__
#include <unistd.h>
static void write_fclose(FILE *out) {
  fflush(out);
  fsync(fileno(out));
  fclose(out);
}
#else
static void write_fclose(FILE *out) {
  fclose(out);
}
#endif

enum JSONTYPE {
  JSONTYPE_NULL = 0,
  JSONTYPE_BOOL = 1,
  JSONTYPE_INT = 2,
  JSONTYPE_UINT = 3,
  JSONTYPE_FLOAT = 4,
  JSONTYPE_DOUBLE = 5,
  JSONTYPE_STRING = 6,
  JSONTYPE_NAME = 7,
  JSONTYPE_ARRAY_OPEN = 8,
  JSONTYPE_ARRAY_CLOSE = 9,
  JSONTYPE_OBJECT_OPEN = 10,
  JSONTYPE_OBJECT_CLOSE = 11,
  JSONTYPE_VECTOR = 12,
  JSONTYPE_QUATERNION = 13,
  JSONTYPE_FLOAT4 = 14,
  JSONTYPE_MATRIX = 15,
  JSONTYPE_FILENAME = 16,
  JSONTYPE_BASE64 = 17,
  JSONTYPE_IMVEC4 = 18
};

JSON_Value * json_parse_string(const char *string);

#define JSONPORTIONLENGTH ((sizeof(float)*128*128*4/3+128)*2) // ensure the biggest element is atleast one time writable (in this case the distanceField of the brushes

void loadArray(Array<char> *arr, FILE *in) {
  fseek(in,0,SEEK_END);
  unsigned int fileLen = ftell(in);
  fseek(in,0,SEEK_SET);
  Templated<char>::arrayResize(*arr,fileLen);
  Array<char> &arr2 = *arr; // seems to be an openWatcom2 bug?
  fread(&(arr2[0]),1,fileLen,in);
}

void readJson(Array<char> *arr, String *string) {
  Templated<char>::arrayResize(*arr,string->length()+1);
  (*arr)[string->length()] = 0x00;
  for (int i = 0; i < string->length(); i++) {
    (*arr)[i] = (*string)[i];
  }
}

void writeJson(Array<char> *arr, String *string) {
  string->resize((int)arr->size());
  for (int i = 0; i < string->length(); i++) {
    (*string)[i] = (*arr)[i];
  }
}

#define STARTSERIALIZATION(__save__) int arrayIndex = 0; bool error = false; JSON_Value *jval; Array<JSON_Value*> jvals; Array<char> jsonArray; jsonArray.resize(JSONPORTIONLENGTH); jsonArray[0] = '{'; char *jsonPos = &jsonArray[1]; bool jsonIsSaving = __save__; if (!jsonIsSaving) {readJson(&jsonArray,string);jval=json_parse_string_with_comments(&jsonArray[0]); jvals.push_back(jval); jsonPos = (char*)&jvals; if (jval==NULL) error = true;}
#define FINISHSERIALIZATION() {if (jsonIsSaving) {if (jsonPos[-1] == ',' ) jsonPos--; sprintf(jsonPos,"}");jsonPos++;jsonArray.resize((unsigned int)(jsonPos-&jsonArray[0]));writeJson(&jsonArray,string);}}

#define S_NULL(__name__)  {jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_NULL, __name__, NULL, jsonIsSaving,arrayIndex);}
#define S_BOOL(__name__, __v__)  {bool *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_BOOL, __name__, &(__v__), jsonIsSaving,arrayIndex);}
#define S_INT(__name__, __v__)  {int *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_INT, __name__, &(__v__), jsonIsSaving,arrayIndex);}
#define S_UINT(__name__, __v__)  {unsigned int *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_UINT, __name__, &(__v__), jsonIsSaving,arrayIndex);}
#define S_FLOAT(__name__, __v__)  {float *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_FLOAT, __name__, &(__v__), jsonIsSaving,arrayIndex);}
#define S_DOUBLE(__name__, __v__)  {double *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_DOUBLE, __name__, &(__v__), jsonIsSaving,arrayIndex);}
#define S_STRING(__name__, __v__)  {String *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_STRING, __name__, &(__v__), jsonIsSaving,arrayIndex);}
#define S_BASE64(__name__, __v__, __l__)  {currentBase64Length = __l__; jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_BASE64, __name__, (__v__), jsonIsSaving,arrayIndex);}
#define S_NAME(__name__, __v__, __l__)  {currentNameLength = __l__; char *typeSafe = (__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_NAME, __name__, (__v__), jsonIsSaving,arrayIndex);}
#define S_ARRAY_OPEN(__name__)  jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_ARRAY_OPEN, __name__, NULL, jsonIsSaving,arrayIndex)
#define S_ARRAY_CLOSE()  jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_ARRAY_CLOSE, NULL, NULL, jsonIsSaving,arrayIndex)
#define S_OBJECT_OPEN(__name__)  jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_OBJECT_OPEN, __name__, NULL, jsonIsSaving,arrayIndex)
#define S_OBJECT_CLOSE()  jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_OBJECT_CLOSE, NULL, NULL, jsonIsSaving,arrayIndex)
#define S_FILENAME(__name__, __v__)  {String *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_FILENAME, __name__, &(__v__), jsonIsSaving,arrayIndex);}
#define S_VECTOR(__name__, __v__) {Vector *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_VECTOR, __name__, &(__v__), jsonIsSaving,arrayIndex);}
#define S_MATRIX(__name__, __v__)  {Matrix *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_MATRIX, __name__, &(__v__), jsonIsSaving,arrayIndex);}
#define S_ZIPLAYERDATA(__index__,__layer__) zipLayerData(String("layer")+String::fromInt(__index__),__layer__,jsonIsSaving)
#define S_IMVEC4(__name__, __v__) {ImVec4 *typeSafe = &(__v__); UNUSED(typeSafe); jsonSerialize(&jsonArray, (void**)&jsonPos, JSONTYPE_IMVEC4, __name__, &(__v__), jsonIsSaving,arrayIndex);}

#define S_ZIPARRAY(__fileName__,__v__,__es__) {\
  int a = (int)__v__.size(); S_INT(((__fileName__)+"_ARRAYSIZE").c_str(),a);\
  int b = (int)__es__; S_INT(((__fileName__)+"_ELEMENTSIZE").c_str(),b);\
  if (!save) __v__.resize(a);\
  zipData(save,__fileName__,&(__v__[0]),a*b);\
}


HashMap<unsigned int,unsigned int> idRemap;
Array<unsigned int*> idsToResolve;
#define S_ID(__name__,__id__) {unsigned int before = (__id__); S_UINT(__name__,__id__); unsigned int after = (__id__); idRemap[after] = before; (__id__) = before;} // before is an upcounting value already
#define S_IDREFERENCE(__name__,__id__) {S_UINT(__name__,__id__); idsToResolve.push_back(&(__id__));}
#define S_RESOLVEIDS() {\
  if (!save) {\
    for (int i = 0; i < (int)idsToResolve.size(); i++) {\
      unsigned int *dest = idsToResolve[i];\
      if (idRemap.has(*dest)) *dest = idRemap[*dest]; else *dest = 0;\
    }\
  }\
  idRemap.clear(); idsToResolve.clear();\
}

void zipLayerData(const String &layerName, Layer *layer, bool save);
void zipPalette(const Array<ImVec4> &palette, int colorsPerRow, bool save);
void zipGradient(const Gradient &gradient, bool save);
void zipData(bool save,const String &fileName, void *data, unsigned int byteCount);

//const char *base64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const char *base64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
Array<unsigned char> invBase64;

int currentNameLength = 0;
int currentBase64Length = 0;

String encodeBase64(void *data, unsigned int len) {
  unsigned char *src = (unsigned char *)data;
  String ret;
  ret.resize((len+2)/3*4);
  for (int i = 0; i < (int)ret.size()/4; i++) {
    unsigned char a0 = i*3+0 < len? src[i*3+0] : 0;
    unsigned char a1 = i*3+1 < len ? src[i*3+1] : 0;
    unsigned char a2 = i*3+2 < len ? src[i*3+2] : 0;
    unsigned char d0 = (unsigned char)(a0>>2);
    unsigned char d1 = (unsigned char)(((a0&3)<<4)|(a1>>4));
    unsigned char d2 = (unsigned char)(((a1&15)<<2)|(a2>>6));
    unsigned char d3 = (unsigned char)(a2&63);
    ret[i*4+0] = base64[d0];
    ret[i*4+1] = base64[d1];
    ret[i*4+2] = i*3 + 1 < len ? base64[d2] : '=';
    ret[i*4+3] = i*3 + 2 < len ? base64[d3] : '=';
  }
  return ret;
}

void decodeBase64(const String &base64String, void *dest) {
  if (invBase64.empty()) {
    invBase64.resize(256);
    for (int i = 0; i < 256; i++) invBase64[i] = 0;
    if (strlen(base64) != 64) {glDone(); printf("base64 seems corrupt\n"); exit(0);}
    for (int j = 0; j < 64; j++) invBase64[((unsigned char)base64[j]) & 255] = (unsigned char)j;
  }
  int outputSize = base64String.length()*3/4;
  if (base64String.length()>=1) if (base64String[base64String.length()-1] == '=') outputSize--;
  if (base64String.length()>=2) if (base64String[base64String.length()-2] == '=') outputSize--;

  int k = 0;
  unsigned char *dest2 = (unsigned char*)dest;
  for (int i = 0; i < outputSize; i++) {
    unsigned char a,b,val;
    switch(i % 3) {
    case 0: {a = invBase64[base64String[k]]; b = invBase64[base64String[k+1]]; val = (unsigned char)((a<<2)+((b>>4)&3));} break;
    case 1: {a = invBase64[base64String[k+1]]; b = invBase64[base64String[k+2]]; val = (unsigned char)((a<<4)+((b>>2)&15));} break;
    case 2: {a = invBase64[base64String[k+2]]; b = invBase64[base64String[k+3]]; val = (unsigned char)(((a&3)<<6)+(b & 63)); k+=4;} break;
    }
    dest2[i] = val;
  }
}

int arraySize = 0; 
#define S_ARRAY(__name__,__array__,__elementFunc__) {\
  int k = arrayIndex;\
  S_ARRAY_OPEN(__name__);\
  if (!jsonIsSaving) {\
    (__array__).clear(); (__array__).resize(arraySize);\
  }\
  for (int i = 0; i < (int)((__array__).size()); i++) {\
    arrayIndex = i;\
    __elementFunc__;\
  }\
  S_ARRAY_CLOSE();\
  arrayIndex = k;\
}

#define S_ARRAY_POINTER_RESIZE(__array__,__type__,__count__) {\
  if (!jsonIsSaving) {\
    for (int i1 = 0; i1 < (int)((__array__).size()); i1++) if ((__array__)[i1] != NULL) {delete __array__[i1]; (__array__)[i1]=NULL;}\
    (__array__).clear(); (__array__).resize(__count__);\
    for (int i2 = 0; i2 < (int)((__array__).size()); i2++) (__array__)[i2] = new __type__();\
  }\
}

#define S_POINTER_ARRAY(__name__,__array__,__elementType__,__elementFunc__) {\
  int k = arrayIndex;\
  S_ARRAY_OPEN(__name__);\
  S_ARRAY_POINTER_RESIZE(__array__,__elementType__,arraySize);\
  for (int i = 0; i < (int)((__array__).size()); i++) {\
    arrayIndex = i;\
    __elementFunc__;\
  }\
  S_ARRAY_CLOSE();\
  arrayIndex = k;\
}

#define S_CARRAY(__name__,__array__,__elementFunc__,__count__) {\
  int k = arrayIndex;\
  S_ARRAY_OPEN(__name__);\
  for (int i = 0; i < (__count__); i++) {\
    arrayIndex = i;\
    __elementFunc__;\
  }\
  S_ARRAY_CLOSE();\
  arrayIndex = k;\
}

#define _D(__double__) doubleToString(__double__).c_str()
#define _F(__float__) floatToString(__float__).c_str()
String doubleToString(double v) {
  String ret = String::fromDouble(v);
  int pointPos = ret.find(".");
  if (pointPos>=0) {
    for (int i = ret.length()-1; i >= pointPos; i--) {
      if (ret[i]=='0'||ret[i]=='.') {ret.resize(i);continue;}
      break;
    }
    if (ret.empty()) ret = "0";
  }
  return ret;
}
String floatToString(float v) {
  return doubleToString(v);
}

void jsonSerialize(void *json, void **jsonPos, int type, const char *name, void *data, bool save, int arrayIndex) {
  if (save) {
    Array<char> *w = (Array<char>*)json;
    char *oldPos = *(char**)jsonPos;
    char *newPos = oldPos;
    size_t len = &(*w)[w->size()] - oldPos;
    switch(type) {
      case JSONTYPE_NULL: {newPos = json_null( oldPos, name, &len );} break;
      case JSONTYPE_BOOL: {newPos = json_bool( oldPos, name, *((bool*)data), &len );} break;
      case JSONTYPE_INT: {newPos = json_int( oldPos, name, *((int*)data), &len );} break;
      case JSONTYPE_UINT: {newPos = json_uint( oldPos, name, *((unsigned int*)data), &len );} break;
      case JSONTYPE_FLOAT: {double v = *((float*)data); newPos = json_double( oldPos, name, v, &len );} break;
      case JSONTYPE_DOUBLE: {newPos = json_double( oldPos, name, *((double*)data), &len );} break;
      case JSONTYPE_STRING: {String str = *(String*)data; newPos = json_str( oldPos, name, str.c_str() != NULL ? str.c_str() : "", &len );} break;
      case JSONTYPE_NAME: {String str = (const char *)data; newPos = json_str( oldPos, name, str.c_str() != NULL ? str.c_str() : "", &len );} break;
      case JSONTYPE_ARRAY_OPEN: {newPos = json_arrOpen( oldPos, name, &len );} break;
      case JSONTYPE_ARRAY_CLOSE: {newPos = json_arrClose( oldPos,&len );} break;
      case JSONTYPE_OBJECT_OPEN: {newPos = json_objOpen( oldPos, name, &len );} break;
      case JSONTYPE_OBJECT_CLOSE: {newPos = json_objClose( oldPos,&len );} break;
      case JSONTYPE_FILENAME: {String str = toLocalFileName(*(String*)data); newPos = json_str( oldPos, name, str.c_str() != NULL ? str.c_str() : "", &len );} break;
      case JSONTYPE_BASE64: { String str = encodeBase64(data,currentBase64Length); newPos = json_str( oldPos, name, str.c_str() != NULL ? str.c_str() : "", &len );} break;
      case JSONTYPE_VECTOR: {Vector *v = (Vector*)data; sprintf(tempBuffer,"%s,%s,%s,%s", _D(v->x), _D(v->y), _D(v->z), _D(v->w)); newPos = json_str( oldPos, name, tempBuffer, &len );} break;
      case JSONTYPE_MATRIX: {double *v = ((Matrix*)data)->m; sprintf(tempBuffer,"%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s", _D(v[0]), _D(v[1]), _D(v[2]), _D(v[3]), _D(v[4]), _D(v[5]), _D(v[6]), _D(v[7]), _D(v[8]), _D(v[9]), _D(v[10]), _D(v[11]), _D(v[12]), _D(v[13]), _D(v[14]), _D(v[15])); newPos = json_str( oldPos, name, tempBuffer, &len );} break;
      case JSONTYPE_IMVEC4: {ImVec4 *v = (ImVec4*)data; sprintf(tempBuffer,"%s,%s,%s,%s", _D(v->x), _D(v->y), _D(v->z), _D(v->w)); newPos = json_str( oldPos, name, tempBuffer, &len );} break;
    }
    int posInString = (int)(newPos - &(*w)[0]);
    if (posInString > (int)(w->size())-(int)JSONPORTIONLENGTH) {
      w->resize(w->size() + JSONPORTIONLENGTH*2);
      newPos = &(*w)[0] + posInString;
    }
    *jsonPos = newPos;
  }
  if (!save) {
    Array<JSON_Value*> *jvals = *(Array<JSON_Value*>**)jsonPos;
    JSON_Value *jval = jvals->back();
    JSON_Value *val = NULL;
    switch(json_value_get_type(jval)) {
      case JSONObject: {val = json_object_get_value(json_value_get_object(jval), name);} break;
      case JSONArray: {val = json_array_get_value(json_value_get_array(jval), arrayIndex);} break;
    }
    bool has = json_value_get_type(val)!=JSONError;
    switch(type) {
      case JSONTYPE_NULL: {} break;
      case JSONTYPE_BOOL: {if(!has)break;*((bool*)data) = json_value_get_boolean(val)?true:false;} break;
      case JSONTYPE_INT: {if(!has)break;*((int*)data) = (int)json_value_get_number(val);} break;
      case JSONTYPE_UINT: {if(!has)break;*((unsigned int*)data) = (unsigned int)json_value_get_number(val);} break;
      case JSONTYPE_FLOAT: {if(!has)break;*((float*)data) = (float)json_value_get_number(val);} break;
      case JSONTYPE_DOUBLE: {if(!has)break;*((double*)data) = (double)json_value_get_number(val);} break;
      case JSONTYPE_STRING: {if(!has)break;*(String*)data = (const char *)json_value_get_string(val);} break;
      case JSONTYPE_NAME: {if(!has)break;sprintf((char*)data,"%s",(const char *)json_value_get_string(val));} break;
      case JSONTYPE_ARRAY_OPEN: {jvals->push_back(val);arraySize=(int)json_array_get_count(json_value_get_array(val));} break;
      case JSONTYPE_ARRAY_CLOSE: {jvals->pop_back();} break;
      case JSONTYPE_OBJECT_OPEN: {jvals->push_back(val);} break;
      case JSONTYPE_OBJECT_CLOSE: {jvals->pop_back();} break;
      case JSONTYPE_FILENAME: {if(!has)break;*(String*)data = fromLocalFileName((const char *)json_value_get_string(val));} break;
      case JSONTYPE_BASE64: {if(!has)break; decodeBase64(String((const char *)json_value_get_string(val)),data); } break;
      case JSONTYPE_VECTOR: {if(!has)break;Vector *v = (Vector*)data; String t = (const char *)json_value_get_string(val); sscanf(t.c_str(),"%lf,%lf,%lf,%lf", &v->x, &v->y, &v->z, &v->w);} break;
      case JSONTYPE_MATRIX: {if(!has)break;double *v = ((Matrix*)data)->m; String t = (const char *)json_value_get_string(val); sscanf(t.c_str(),"%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9], &v[10], &v[11], &v[12], &v[13], &v[14], &v[15]);} break;
      case JSONTYPE_IMVEC4: {if(!has)break;ImVec4 *v = (ImVec4*)data; String t = (const char *)json_value_get_string(val); sscanf(t.c_str(),"%f,%f,%f,%f", &v->x, &v->y, &v->z, &v->w);} break;
    }
  }
}

String tempName;

String getTempFileName(const char *path) {
  String name = String(path)+"TMP.TMP";
  dosRemoveFile(name.c_str());
  return name;
}

FILE *createTempFile(const char *path, const char *writeMode) {
  tempName = getTempFileName(path);
  return fopen(dosFileName(tempName).c_str(),writeMode);
}

void renameTempFile(const char *path, const char *fileName) {
  String tempName = String(path)+"TMP.TMP";
  String fullName = String(path) + fileName;
  if (!doslfnDeleteFiles(fullName.c_str(),false)) {
    dosRemoveFile(fullName.c_str());
  }
  if (!doslfnRename(tempName.c_str(),fullName.c_str())) {
    rename(tempName.c_str(),fullName.c_str());
  }
}

void fileError(const char *fileName) {
  fileErrors.push_back(String(fileName));
  errorWindow(true);
}

void verifyFile(const char *shortPath, const char *longFileName, bool additionalSucceed = true) {
  UNUSED(additionalSucceed);
  String fullName = String(shortPath) + longFileName;
  FILE *in = fopen(dosFileName(shortFileName(dosFileName(fullName))).c_str(),"rb");
  if (in == NULL) {
    fileError(longFileName);
    return;
  }
  fseek(in,0,SEEK_END);
  int fileSize = ftell(in);
  fseek(in,0,SEEK_SET);
  Array<unsigned char> buffer; int bucketMax = 256*1024; buffer.resize(bucketMax);
  while(fileSize>0) {
    int bucket = fileSize >= bucketMax ? bucketMax : fileSize;
    int read = (int)fread(&buffer[0],1,bucket,in);
    if (read != bucket) {
      fileError(longFileName);
      break;
    }
    fileSize -= bucket;
  }
  fclose(in);
}

String getStringFromFile(const char *shortPath, const char *longFileName) {
  String fullFileName = shortFileName(dosFileName(String(shortPath)+String(longFileName)));
  String string;
  FILE *in = fopen(dosFileName(fullFileName).c_str(),"rb");
  if (in == NULL) return String("");
  fseek(in,0,SEEK_END);
  unsigned int fileLen = ftell(in);
  if (fileLen == 0) return String("");
  fseek(in,0,SEEK_SET);
  string.resize(fileLen);
  fread(&string[0],1,fileLen,in);
  fclose(in);
  return string;
}

void putStringToFile(const String &string, const char *shortPath, const char *longFileName) {
  FILE *out = createTempFile(shortPath,"wb");
  if (!string.empty()) fwrite(&string[0],1,string.size(),out);
  write_fclose(out);
  renameTempFile(shortPath, longFileName);
  verifyFile(shortPath, longFileName, true);
  savedSomething();
}


bool serializeBrushes(Array<Brush*> &brushes, bool save, String *string) {
  STARTSERIALIZATION(save);
  if (error) {return false;}

  String id = "WYPA BRUSHES"; S_STRING("id",id);
  S_POINTER_ARRAY("brushes",brushes,Brush,S_BRUSH(NULL,brushes[i]));

  FINISHSERIALIZATION();
  return true;
}

Matrix inverse2(const Matrix &a);

#define S_WORKSPACE(__name__)\
  S_DIALOGS_CPP();\
  S_COLORFLD_CPP();\
  S_CONFIG_CPP();\
  S_LAYERS_CPP();\
  S_LAYERV_CPP();\
  S_MENUBAR_CPP();\
  S_NAVIGATOR_CPP();\
  S_TOOLBAR_CPP();\
  S_TOOLS_CPP();\
  S_TOOLVIEW_CPP();\
  S_TEXT_CPP();\
  S_UNDO_CPP();\
  S_HOTKEYS_CPP();\
  S_FILTER_CPP();\
  S_GALLERY_CPP();

bool serializeCanvas(Array<Canvas*> &canvas, bool save, String *string) {
  STARTSERIALIZATION(save);
  if (error) { return false;}

  String id = "WYPA IMAGE FILE"; S_STRING("id",id);

  S_WORKSPACE("workspace");
  S_POINTER_ARRAY("brushes",brushes,Brush,S_BRUSH(NULL,brushes[i]));
  S_POINTER_ARRAY("canvas",canvas,Canvas,S_CANVAS(NULL,canvas[i]));

  FINISHSERIALIZATION();
  return true;
}


int statusBarProgress = 0;
bool escapeWasPressed = false;

bool updateStatusBar() {
  int statusBarHeight = 16;
  int statusBarWidth = main_window_xres / 4;
  int statusBarX0 = glFrameBufferWidth/2-statusBarWidth/2;
  int statusBarY0 = glFrameBufferHeight/2-statusBarHeight/2;
  int statusBarX1 = statusBarX0 + statusBarWidth;
  int statusBarY1 = statusBarY0 + statusBarHeight;
  int statusBarParts = 16;
  int cell = statusBarProgress % statusBarParts;
  for (int x = statusBarX0; x < statusBarX1; x++) {
    int c = (x-statusBarX0)*statusBarParts/(statusBarX1-statusBarX0);
    unsigned int col = 0xff000000;
    if (c == cell) col = 0xff00ff00;
    for (int y = statusBarY0; y < statusBarY1; y++) {
      glFrameBuffer[x+y*glFrameBufferWidth] = col;
    }
  }
  statusBarProgress++;
  if (refreshMasked) glRefreshMasked(); else glRefresh();
  escapeWasPressed = false;
  if (glNextKey() == GL_VK_ESCAPE) {escapeWasPressed = true; return true;}
  return false;
}

void initStatusBar() {
  statusBarProgress = 0;
  escapeWasPressed = false;
  updateStatusBar();
}

String longFileName(const String &a) {
  if (a[0]>='A'&&a[0]<='B') return unixFileName(a);
  if (!doslfnLongPath(longFileNameBuffer,dosFileName(a).c_str())) return unixFileName(a);
  return unixFileName(String(longFileNameBuffer));
}

String shortFileName(const String &a) {
  if (a[0]>='A'&&a[0]<='B') return unixFileName(a);
  if (!doslfnShortPath(longFileNameBuffer,dosFileName(a).c_str())) return unixFileName(a);
  return unixFileName(String(longFileNameBuffer));
}

void getFileArray(Array<unsigned char> *arr,const String &maybeExtendedFileName) {
  arr->resize(0);
  String fullFileName = shortFileName(dosFileName(maybeExtendedFileName));
  FILE *in = fopen(dosFileName(fullFileName).c_str(),"rb");
  if (in == NULL) return;
  fseek(in,0,SEEK_END);
  unsigned int fileLen = ftell(in);
  fseek(in,0,SEEK_SET);
  Templated<unsigned char>::arrayResize(*arr,fileLen);
  fread(&(*arr)[0],1,fileLen,in);
  fclose(in);
}

void importImage(const char *shortPath, const char *longFileName) {
  addPicture(String(shortPath)+String(longFileName));
  loadedSomething();
}

void insertImageLayers(const char *shortPath, const char *longFileName) {
  insertPicture(String(shortPath)+String(longFileName));
  loadedSomething();
}

void exportLayers(const char *shortPath, const char *longFileName) {
  Layer *l = currentCanvas->getSelectionAsLayer(false,false,false);
  if (l == NULL) return;
  l->bakeMagic(false); // needed for single layer wyp images
  tempName = getTempFileName(shortPath);
  RGBAImage img;
  img.data = l->pixels;
  img.width = l->width;
  img.height = l->height;
  img.savePNG(tempName.c_str());
  renameTempFile(shortPath, longFileName);
  savedSomething();
  verifyFile(shortPath, longFileName, true);
  delete l;
}

void exportPNG(const char *shortPath, const char *longFileName) {
  Layer *l = currentCanvas->getSelectionAsLayer(false,true,true);
  if (l == NULL) return;
  l->bakeMagic(false); // needed for single layer wyp images
  tempName = getTempFileName(shortPath);
  RGBAImage img;
  img.data = l->pixels;
  img.width = l->width;
  img.height = l->height;
  img.savePNG(tempName.c_str());
  renameTempFile(shortPath, longFileName);
  savedSomething();
  verifyFile(shortPath, longFileName, true);
  delete l;
}

void exportLayersRaw(const char *shortPath, const char *longFileName, bool applyColorTransform) {
  int k = 0;
  initStatusBar();
  for (int i = 0; i < (int)currentCanvas->layers.size(); i++) {
    Layer *l = currentCanvas->layers[i];
    if ((l->state.selected||l->state.active) && l->width*l->height>0) {
      tempName = getTempFileName(shortPath);
      RGBAImage img;
      img.data = new unsigned int[l->width*l->height];
      memcpy(img.data,l->pixels,l->width*l->height*sizeof(unsigned int));
      if (applyColorTransform) {
        for (int j = 0; j < l->width*l->height; j++) {
          if (l->colorTransform.useTransparentColor) img.data[j] = l->colorTransform.applyTransparentColor(img.data[j]);
          if (l->colorTransform.useColorTransform) img.data[j] = l->colorTransform.applyColorTransform(img.data[j]);
          if (l->colorTransform.useLut) img.data[j] = l->colorTransform.applyLut(img.data[j]);
          if (l->colorTransform.usePosterize) img.data[j] = l->colorTransform.applyPosterize(img.data[j]);
          if (l->colorTransform.useThreshold) img.data[j] = l->colorTransform.applyThreshold(img.data[j]);
          if (l->colorTransform.useQuantization) img.data[j] = quantizeFast(img.data[j], l->colorTransform.ditherStrength, j % l->width, j / l->width, l->colorTransform.paletteShift);
        }
      }
      img.width = l->width;
      img.height = l->height;
      img.savePNG(tempName.c_str());
      delete[] img.data;
      String longName = String(longFileName);
      String name = getName(longName);
      String ext = getExtension(longName);
      longName = name + String::fromInt(k) + ext; k++;
      renameTempFile(shortPath, longName.c_str());
      verifyFile(shortPath, longName.c_str(), true);
      updateStatusBar();
    }
  }
  savedSomething();
}

void insertPSD(const char *shortPath, const char *longFileName) {
  String fullFileName = shortFileName(dosFileName(String(shortPath)+String(longFileName)));
  PSDImage *img = new PSDImage();
  if (img->Load(dosFileName(fullFileName).c_str())) {
    int pos = 0;
    for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.active) {pos = i; break;}
    int w = img->header.Columns;
    int h = img->header.Rows;
    int l = img->NumLayers();
    if (h > 0 && w > 0 && l > 1) {
      for (int i = 0; i < l; i++) {
        int width,height,offset_x,offset_y;
        unsigned int *imageData = img->GetLayerData(i, width, height, offset_x, offset_y);
        if (imageData==NULL) continue;
        if (width == 0) continue;
        if (height == 0) continue;
        Layer *l = new Layer();
        l->init(width,height);
        l->mode = LAYERMODE_ALPHA;
        for (int j = 0; j < width * height; j++) {
          l->pixels[j] = swapRB(imageData[j]);
        }
        l->convertToPremul();
        l->transform.translate(-offset_x,-offset_y);
        const PSDImage::psd_layer *k = img->GetLayer(i);
        memcpy(l->name,k->name,LAYERNAMEMAX);
        l->name[LAYERNAMEMAX-1] = 0;
        l->state.visible = k->hidden ? false : true;
        bool has_opacity = k->has_opacity ? true : false;
        l->state.alpha = (float)(has_opacity ? k->opacity/255.0 : 1);
        currentCanvas->insertLayer(l,pos); //pos++; (layers are stored bottom to top in a psd)
      }
    }
  }
  loadedSomething();
  delete img;
}

NSVGimage* image = NULL;

RGBAImage getSVGImage(const String &fullFileName, float scale) {
  RGBAImage ret;
  NSVGimage *svg = nsvgParseFromFile(dosFileName(shortFileName(dosFileName(fullFileName))).c_str(), "px", 96);
  if (svg == NULL) {
    return ret;
  }
  NSVGrasterizer* rast = nsvgCreateRasterizer();
  int w = (int)ceil(svg->width*scale);
  int h = (int)ceil(svg->height*scale);
  unsigned int* img = (unsigned int*)malloc(w*h*4);
  nsvgRasterize(rast, svg, 0,0,scale, (unsigned char*)img, w, h, w*4);
  nsvgDelete(svg);
  nsvgDeleteRasterizer(rast);
  for (int j = 0; j < w * h; j++) {
    img[j] = swapRB(img[j]);
  }
  ret.data = img;
  ret.width = w;
  ret.height = h;
  return ret;
}

float getSVGImageScaleForWidth(const String &fullFileName, float width) {
  NSVGimage *svg = nsvgParseFromFile(dosFileName(shortFileName(dosFileName(fullFileName))).c_str(), "px", 96);
  if (svg == NULL) {
    return 0;
  }
  float scale = (float)width/svg->width;
  nsvgDelete(svg);
  return scale;
}

void insertSVGResized(int layerWidth, int layerHeight, float scale)
{
  if (image == NULL) return;
  NSVGrasterizer* rast = nsvgCreateRasterizer();
  int w = (int)ceil(layerWidth*scale);
  int h = (int)ceil(layerHeight*scale);
  unsigned int* img = (unsigned int*)malloc(w*h*4);
  nsvgRasterize(rast, image, 0,0,scale, (unsigned char*)img, w, h, w*4);
  nsvgDelete(image);
  nsvgDeleteRasterizer(rast);
  Layer *l = new Layer();
  l->init(w,h);
  for (int j = 0; j < w * h; j++) {
    l->pixels[j] = swapRB(img[j]);
  }
  free(img);
  int pos = 0;
  for (int i = 0; i < (int)currentCanvas->layers.size(); i++) if (currentCanvas->layers[i]->state.active) {pos = i; break;}
  currentCanvas->insertLayer(l,pos);
  loadedSomething();
}

void insertSVG(const char *shortPath, const char *longFileName) {
  String fullFileName = shortFileName(dosFileName(String(shortPath)+String(longFileName)));
  image = nsvgParseFromFile(dosFileName(fullFileName).c_str(), "px", 96);
  if (image == NULL) {
    return;
  }
  dialogInsertSVG(true,(int)image->width,(int)image->height);
  loadedSomething();
}

void getLines(Array<String> &ret, const char *string) {
  ret.clear();
  int len = (int)strlen(string);
  String k="";
  for (int i = 0; i < len; i++) {
    char c = string[i];
    if (c == 0x0d || c == 0x0a) {
      ret.push_back(k);
      k = "";      
      if (i < len-1 && (c == 0x0d && string[i+1]==0x0a)) {i++;}
      if (i < len-1 && (c == 0x0a && string[i+1]==0x0d)) {i++;}
      continue;
    }
    k += String::fromChar(c);
  }
  if (!k.empty()) ret.push_back(k);
}

void paletteFromString(const char *str) {
  if (str == NULL) return;
  Array<String> lines; getLines(lines, str);
  if ((int)lines.size()<1) return;
  int a[4];
  if (sscanf(lines[0].c_str(),"%d",&a[0])==1) paletteColorsPerRow = a[0];
  palette.clear();
  for (int i = 1; i < (int)lines.size(); i++) {
    if (sscanf(lines[i].c_str(),"%d %d %d %d",&a[0],&a[1],&a[2],&a[3])==4) {
      if (a[0]<0) a[0] = 0;
      if (a[1]<0) a[1] = 0;
      if (a[2]<0) a[2] = 0;
      if (a[3]<0) a[3] = 0;
      if (a[0]>255) a[0] = 255;
      if (a[1]>255) a[1] = 255;
      if (a[2]>255) a[2] = 255;
      if (a[3]>255) a[3] = 255;
      palette.push_back(getImVec4Color(a[0]+(a[1]<<8)+(a[2]<<16)+(a[3]<<24)));
    }
  }
}

String getPaletteString(const Array<ImVec4> &palette, int paletteColorsPerRow) {
  String ret;
  char zwo[256];
  sprintf(zwo,"%d\n",paletteColorsPerRow);
  ret += String(zwo);
  for (int i = 0; i < (int)palette.size(); i++) {
    int r = int(palette[i].x*255.f);
    int g = int(palette[i].y*255.f);
    int b = int(palette[i].z*255.f);
    int a = int(palette[i].w*255.f);
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    if (a < 0) a = 0;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    if (a > 255) a = 255;
    sprintf(zwo,"%d %d %d %d\n",r,g,b,a);
    ret += String(zwo);
  }
  return ret;
}


void loadPalette(const char *shortPath, const char *longFileName) {
  Array<unsigned char> arr;
  getFileArray(&arr,String(shortPath)+String(longFileName));
  if (arr.empty()) return;
  paletteFromString((const char *)&arr[0]);
  updatePalette();
  loadedSomething();
}

void savePalette(const char *shortPath, const char *longFileName) {
  FILE *out = createTempFile(shortPath,"w");
  String string = getPaletteString(*paletteToSave,paletteColorsPerRow);
  fprintf(out,"%s",string.c_str());
  write_fclose(out);
  renameTempFile(shortPath, longFileName);
  verifyFile(shortPath, longFileName, true);
  savedSomething();
}

void gradientFromString(const char *str) {
  if (str == NULL) return;
  Array<String> lines; getLines(lines, str);
  if ((int)lines.size()<1) return;
  gradient.elements.clear();
  float pos;
  int a[4]; 
  char step;
  for (int i = 0; i < (int)lines.size(); i++) {
    if (sscanf(lines[i].c_str(),"%f %d %d %d %d %c",&pos,&a[0],&a[1],&a[2],&a[3],&step)==6) {
      if (a[0]<0) a[0] = 0;
      if (a[1]<0) a[1] = 0;
      if (a[2]<0) a[2] = 0;
      if (a[3]<0) a[3] = 0;
      if (a[0]>255) a[0] = 255;
      if (a[1]>255) a[1] = 255;
      if (a[2]>255) a[2] = 255;
      if (a[3]>255) a[3] = 255;
      GradientElement e;
      e.color = a[0]+(a[1]<<8)+(a[2]<<16)+(a[3]<<24);
      e.isStep = step == 's' ? true : false;
      if (pos < 0) pos = 0;
      if (pos > 100000) pos = 100000;
      e.position = pos;
      gradient.elements.push_back(e);
    }
  }
  updateGradient();
}

String getGradientString(const Gradient &gradient) {
  String ret;
  char zwo[256];
  for (int i = 0; i < (int)gradient.elements.size(); i++) {
    const GradientElement *e = &gradient.elements[i];
    float pos = e->position;
    int r = e->color & 255;
    int g = (e->color>>8) & 255;
    int b = (e->color>>16) & 255;
    int a = (e->color>>24) & 255;
    bool step = e->isStep;
    sprintf(zwo,"%f %d %d %d %d %c\n",pos,r,g,b,a,step ? 's' : 'l');
    ret += String(zwo);
  }
  return ret;
}

void loadGradient(const char *shortPath, const char *longFileName) {
  Array<unsigned char> arr;
  getFileArray(&arr,String(shortPath)+String(longFileName));
  if (arr.empty()) return;
  const char *str = (char*)&arr[0];
  gradientFromString(str);
  loadedSomething();
}

void saveGradient(const char *shortPath, const char *longFileName) {
  FILE *out = createTempFile(shortPath,"w");
  
  String gradientString = getGradientString(gradient);
  fprintf(out,"%s",gradientString.c_str());

  write_fclose(out);
  renameTempFile(shortPath, longFileName);
  verifyFile(shortPath, longFileName, true);
  savedSomething();
}

void loadColorMatrix(const char *shortPath, const char *longFileName) {
  Layer *l = currentCanvas->getActiveLayer(); 
  if (l != NULL) {
    Array<unsigned char> arr;
    getFileArray(&arr,String(shortPath)+String(longFileName));
    if (!arr.empty()) {
      const char *str = (char*)&arr[0];
      Array<String> lines; getLines(lines, str);
      if ((int)lines.size() == 5) {
        for (int i = 0; i < 5; i++) {
          float a[4];
          if (sscanf(lines[i].c_str(),"%f %f %f %f",&a[0],&a[1],&a[2],&a[3])==4) {
            l->colorTransform.colorMatrix[i*4+0] = a[0];
            l->colorTransform.colorMatrix[i*4+1] = a[1];
            l->colorTransform.colorMatrix[i*4+2] = a[2];
            l->colorTransform.colorMatrix[i*4+3] = a[3];
          }
        }
        loadedSomething();
      }
    }
  }
  shouldUpdateAll = true;
}

void saveColorMatrix(const char *shortPath, const char *longFileName) {
  Layer *l = currentCanvas->getActiveLayer(); 
  if (l != NULL) {
    FILE *out = createTempFile(shortPath,"w");
    if (out != NULL) {
      for (int i = 0; i < 5; i++) {
        fprintf(out,"%f %f %f %f\n"
          ,l->colorTransform.colorMatrix[i*4+0]
          ,l->colorTransform.colorMatrix[i*4+1]
          ,l->colorTransform.colorMatrix[i*4+2]
          ,l->colorTransform.colorMatrix[i*4+3]);
      } 
      write_fclose(out);
      renameTempFile(shortPath, longFileName);
      verifyFile(shortPath,longFileName, true);
      savedSomething();
    }
  }
}

class ZipDesc {
public:
  ZipDesc() {
    sprintf(fileName,"%s","");
    data = NULL;
    dataSize = 0;
  }
  ZipDesc(const String &fileName, void *data, int dataSize) {
    sprintf(this->fileName,"%s",fileName.c_str());
    this->data = data;
    this->dataSize = dataSize;
  }
  char fileName[512];
  void *data;
  int dataSize;
};

bool writeZippedFiles(const Array<ZipDesc> &desc, const char *shortPath, const char *longFileName) {
  bool ret = false;
  mz_zip_archive zip;
  mz_zip_zero_struct(&zip);
  FILE *out = createTempFile(shortPath, "wb");
  if (out == NULL) return false;
  if (!mz_zip_writer_init_cfile(&zip, out, 0)) return ret;
  ret = true;
  for (int i = 0; i < (int)desc.size(); i++) {
    if (!mz_zip_writer_add_mem(&zip, desc[i].fileName, desc[i].data, desc[i].dataSize, MZ_BEST_COMPRESSION|MZ_ZIP_FLAG_ASCII_FILENAME)) ret = false;
  }
  if (!mz_zip_writer_finalize_archive(&zip)) ret = false;
  if (!mz_zip_writer_end(&zip)) ret = false;
  write_fclose(out);
  renameTempFile(shortPath, longFileName);
  verifyFile(shortPath, longFileName, true);
  savedSomething();
  return ret;
}

bool readZippedFile(const char *shortPath, const char *longFileName, const char *inZipFileName, Array<unsigned char> &array) {
  bool ret = false;
  array.clear();
  String fullFileName = shortFileName(dosFileName(String(shortPath)+String(longFileName)));
  String fileName = dosFileName(fullFileName);
  String toLookFor = toLower(unixFileName(inZipFileName));
  FILE *in = fopen(fileName.c_str(),"rb"); if (in == NULL) return ret;
  mz_zip_archive zip;  mz_zip_archive_file_stat file_stat;  mz_zip_zero_struct(&zip);

  if (mz_zip_reader_init_cfile(&zip, in, 0, MZ_ZIP_FLAG_ASCII_FILENAME)) {
    unsigned int fileCount = mz_zip_reader_get_num_files(&zip);
    for (int i = 0; i < (int)fileCount; i++) {
      if (mz_zip_reader_file_stat(&zip, i, &file_stat)) {
        String a = (const char *)file_stat.m_filename; a = toLower(unixFileName(a));
        if (a == toLookFor) {
          Templated<unsigned char>::arrayResize(array,(size_t)file_stat.m_uncomp_size);
          if (mz_zip_reader_extract_to_mem(&zip,i, &(array[0]), array.size(), MZ_ZIP_FLAG_ASCII_FILENAME)) {
            ret = true;
          }
          break;
        }
      }
    }
    mz_zip_reader_end(&zip);
  }
  fclose(in);
  loadedSomething();
  return ret;
}

String getStringFromZippedFile(const char *shortPath, const char *longFileName, const char *inZipFileName) {
  static Array<unsigned char> array;
  array.clear();
  readZippedFile(shortPath, longFileName, inZipFileName, array);
  String ret = "";
  ret.resize((int)array.size());
  memcpy(&ret[0],&array[0],array.size()*sizeof(unsigned char));
  return ret;
}

void getBrushesArray(Array<Brush *> &dest, const char *shortPath, const char *longFileName) {
  //String string = getStringFromFile(shortPath,longFileName);
  String string = getStringFromZippedFile(shortPath,longFileName,"brushes.jsn");
  if (!string.empty()) {
    serializeBrushes(dest, false, &string);
  }
}

void putBrushesArray(Array<Brush *> &source, const char *shortPath, const char *longFileName) {
  if (!source.empty()) {
    String string;
    serializeBrushes(source, true, &string);
    //putStringToFile(string, shortPath,longFileName);
    Array<ZipDesc> desc; desc.push_back(ZipDesc("brushes.jsn",&string[0], string.size())); writeZippedFiles(desc, shortPath, longFileName);
  }
}

void loadBrush(const char *shortPath, const char *longFileName) {
  if ((unsigned int)currentBrush<=brushes.size()) {
    Array<Brush *> brushesHere; getBrushesArray(brushesHere, shortPath, longFileName);
    if (brushesHere.size()>0) {
      delete brushes[currentBrush];
      brushes[currentBrush] = brushesHere[0];
      brushes[currentBrush]->update();
    }
  }
  loadedSomething();
}

void saveBrush(const char *shortPath, const char *longFileName) {
  if ((unsigned int)currentBrush<=brushes.size()) {
    Array<Brush *> brushesHere; 
    brushesHere.push_back(brushes[currentBrush]);
    putBrushesArray(brushesHere, shortPath, longFileName);
  }
  savedSomething();
  verifyFile(shortPath, longFileName, true);
}

void loadBrushes(const char *shortPath, const char *longFileName) {
  Array<Brush *> brushesHere; getBrushesArray(brushesHere, shortPath, longFileName);
  for (int i = 0; i < (int)brushes.size(); i++) delete brushes[i];
  brushes.resize(brushesHere.size());
  for (int i2 = 0; i2 < (int)brushes.size(); i2++) brushes[i2] = brushesHere[i2];
  currentBrush = 0;
}

void saveBrushes(const char *shortPath, const char *longFileName) {
  Array<Brush *> brushesHere; 
  for (int i = 0; i < (int)brushes.size(); i++) brushesHere.push_back(brushes[i]);
  putBrushesArray(brushesHere, shortPath, longFileName);
}

#define SVGSAMPLEBRUSHWIDTH 256

void loadBrushShape(const char *shortPath, const char *longFileName) {
  if ((unsigned int)currentBrush>=brushes.size()) return;
  Brush *brush = brushes[currentBrush];
  String fullFileName = shortFileName(dosFileName(String(shortPath)+String(longFileName)));
  float scale = getSVGImageScaleForWidth(fullFileName, SVGSAMPLEBRUSHWIDTH);
  if (scale == 0) {brush->isDistanceField = false; brush->update(); return;}
  RGBAImage rgba = getSVGImage(fullFileName,scale);
  if (rgba.data == NULL) {brush->isDistanceField = false; brush->update(); return;}
  scanSampleDistanceField(brush, rgba);
  brush->isDistanceField = true;
  brush->update();
  rgba.free();
  loadedSomething();
}

mz_zip_archive globalZip;
const char *readZipShortPath = "";
const char *readZipLongFileName = "";

void stbi_write_func_array(void *context, void *data, int size) {
  Array<unsigned char> *arr = (Array<unsigned char> *)context;
  if (arr != NULL) {
    Templated<unsigned char>::arrayResize(*arr, size);
    memcpy(&((*arr)[0]),data,size);
  }
}

void zipLayerData(const String &layerName, Layer *layer, bool save) {
  updateStatusBar();
  mz_zip_archive &zip = globalZip;
  String fileName = layerName + ".png";
  if (save) {
    RGBAImage w2;
    w2.data = layer->pixels;
    w2.width = layer->width;
    w2.height = layer->height;
    if (w2.data != NULL && w2.width>0 && w2.height>0) {
      Array<unsigned char> pngData; stbi_write_png_to_func(stbi_write_func_array, &pngData, w2.width, w2.height, 4, w2.data, w2.width*4);
      mz_zip_writer_add_mem(&zip, fileName.c_str(), &pngData[0], pngData.size(), MZ_BEST_COMPRESSION|MZ_ZIP_FLAG_ASCII_FILENAME);
      updateStatusBar();
    }
  } else {
    Array<unsigned char> array;
    if (readZippedFile(readZipShortPath, readZipLongFileName, fileName.c_str(), array)) {
      updateStatusBar();
      RGBAImage img = RGBAImage::fromMemory(&array[0],(unsigned int)array.size());
      if (img.data != NULL && img.width>0 && img.height>0) {
        layer->init(img.width,img.height);
        memcpy(layer->pixels,img.data,img.width*img.height*sizeof(unsigned int));
        img.free();
      }
    }
  }
}

void zipData(bool save,const String &fileName, void *data, unsigned int byteCount) {
  updateStatusBar();
  mz_zip_archive &zip = globalZip;
  if (save) {
    mz_zip_writer_add_mem(&zip, fileName.c_str(), data, byteCount, MZ_BEST_COMPRESSION|MZ_ZIP_FLAG_ASCII_FILENAME);
    updateStatusBar();
  } else {
    Array<unsigned char> array;
    if (readZippedFile(readZipShortPath, readZipLongFileName, fileName.c_str(), array)) {
      if (array.size() == byteCount) {
        memcpy(data,&array[0],byteCount);
        updateStatusBar();
      }
    }
  }
}

void zipPalette(const Array<ImVec4> &palette, int colorsPerRow, bool save) {
  updateStatusBar();
  mz_zip_archive &zip = globalZip;
  String fileName = "palette.pa2";
  if (save) {
    String pal = getPaletteString(palette,colorsPerRow);
    mz_zip_writer_add_mem(&zip, fileName.c_str(), &pal[0], pal.size(), MZ_BEST_COMPRESSION|MZ_ZIP_FLAG_ASCII_FILENAME);
    updateStatusBar();
  } else {
    Array<unsigned char> array;
    if (readZippedFile(readZipShortPath, readZipLongFileName, fileName.c_str(), array)) {
      paletteFromString((const char*)&array[0]);
      updateStatusBar();
    }
  }
}

void zipGradient(const Gradient &gradient, bool save) {
  updateStatusBar();
  mz_zip_archive &zip = globalZip;
  String fileName = "gradient.gr2";
  if (save) {
    String grad = getGradientString(gradient);
    mz_zip_writer_add_mem(&zip, fileName.c_str(), &grad[0], grad.size(), MZ_BEST_COMPRESSION|MZ_ZIP_FLAG_ASCII_FILENAME);
    updateStatusBar();
  } else {
    Array<unsigned char> array;
    if (readZippedFile(readZipShortPath, readZipLongFileName, fileName.c_str(), array)) {
      gradientFromString((const char*)&array[0]);
      updateStatusBar();
    }
  }
}

String lastUsedImageFileName = "";

void loadImage(const char *shortPath, const char *longFileName) {
  lastUsedImageFileName = String(shortPath)+String(longFileName);
  initStatusBar();
  bool allWentWell = true;
  readZipShortPath = shortPath;
  readZipLongFileName = longFileName;

  // canvas
  Array<Canvas *> canvasHere;
  String string = getStringFromZippedFile(shortPath,longFileName,"canvas.jsn");
  if (!string.empty()) {
    if (!serializeCanvas(canvasHere, false, &string)) {allWentWell = false;}
  } else allWentWell = false;

  if (allWentWell && canvasHere.empty()) allWentWell = false;

  // finished
  if (allWentWell) {
    addCanvas(canvasHere[0]);
    canvasHere.erase(0,1);
  }

  for (int i = 0; i < (int)canvasHere.size(); i++) delete canvasHere[i];
  canvasHere.clear();

  if (!allWentWell) {
    addPicture(String(shortPath)+String(longFileName));
  }

  loadedSomething();
}

RGBAImage generateThumbFromLayer(Layer *l) {
  RGBAImage ret;
  if (l != NULL) {
    RGBAImage img;
    img.data = l->pixels;
    img.width = l->width;
    img.height = l->height;
    int newWidth = img.width;
    int newHeight = img.height;
    if (newWidth > 0 && newHeight > 0) {
      if (newWidth>newHeight) {
        newHeight = 256*newHeight/newWidth;
        newWidth = 256;
      } else {
        newWidth = 256*newWidth/newHeight;
        newHeight = 256;
      }
      if (newWidth > 0 && newHeight > 0) {
        ret = img.getResized(newWidth,newHeight);
      }
    }
  }
  return ret;
}

void saveImage(const char *shortPath, const char *longFileName) {
  lastUsedImageFileName = String(shortPath) + String(longFileName);
  initStatusBar();
  mz_zip_archive &zip = globalZip;
  mz_zip_zero_struct(&zip);

  FILE *out = createTempFile(shortPath,"wb");
  if (out == NULL) return;
  if (!mz_zip_writer_init_cfile(&zip, out, 0)) return;

  String string; 
  bool allWentWell = true;

  // canvas
  Array<Canvas *> canvasHere; canvasHere.push_back(currentCanvas);
  if (serializeCanvas(canvasHere, true, &string)) {
    if (!mz_zip_writer_add_mem(&zip, "canvas.jsn", &string[0], string.size(), MZ_BEST_COMPRESSION|MZ_ZIP_FLAG_ASCII_FILENAME)) allWentWell = false;
  } else allWentWell = false;

  updateStatusBar();
  Layer *l = currentCanvas->getSelectionAsLayer(false,true,true);
  RGBAImage thumb;

  if (l != NULL) {
    l->bakeMagic(false);
    thumb = generateThumbFromLayer(l);
  } else {
    // this is for pictures with tilemaps, sorry (it maybe needs a lot of memory)
    duplicatePicture(false);
    Canvas *c = canvas.back();  canvas.resize(canvas.size()-1);
    c->resize(c->canvasX1 - c->canvasX0,c->canvasY1 - c->canvasY0);
    Canvas *d = currentCanvas; currentCanvas = c; blitCanvas(); currentCanvas = d;
    Layer *l2 = layerFromCanvas(c);
    thumb = generateThumbFromLayer(l2); 
    delete c;
    delete l2;
  }
 
  if (l != NULL) {
    String fileName = "image.png";
    RGBAImage img;
    img.data = l->pixels;
    img.width = l->width;
    img.height = l->height;
    Array<unsigned char> pngData; stbi_write_png_to_func(stbi_write_func_array, &pngData, img.width, img.height, 4, img.data, img.width*4);
    if (!mz_zip_writer_add_mem(&zip, fileName.c_str(), &pngData[0], pngData.size(), MZ_BEST_COMPRESSION|MZ_ZIP_FLAG_ASCII_FILENAME)) allWentWell = false;
    updateStatusBar();
    delete l;
  }

  if (thumb.data != NULL) {
    if (thumb.width >= 1 && thumb.height >= 1) {
      String fileName = "thumb.png";
      Array<unsigned char> pngData; stbi_write_png_to_func(stbi_write_func_array, &pngData, thumb.width, thumb.height, 4, thumb.data, thumb.width*4);
      if (!mz_zip_writer_add_mem(&zip, fileName.c_str(), &pngData[0], pngData.size(), MZ_BEST_COMPRESSION|MZ_ZIP_FLAG_ASCII_FILENAME)) allWentWell = false;
      updateStatusBar();
    }
    thumb.free();
  }

  if (!mz_zip_writer_finalize_archive(&zip)) allWentWell = false;
  if (!mz_zip_writer_end(&zip)) allWentWell = false;
  write_fclose(out);
  renameTempFile(shortPath, longFileName);

  // finished
  if (allWentWell) {currentCanvas->signSave(); signSaveForUndo();}
  savedSomething();
  verifyFile(shortPath, longFileName, allWentWell);
}

void loadFont(const char *shortPath, const char *longFileName) {
  String fullFileName = String(shortPath)+String(longFileName);
  if (!toLower(fullFileName).endsWith(".ttf")) return;
  Array<unsigned char> *arr = new Array<unsigned char>();
  getFileArray(arr, fullFileName);
  if (!arr->empty()) {
    addFontSource(arr, fullFileName);
  } else {
    delete arr;
  }
}

unsigned int saveFontId = 0;
void saveFont(const char *shortPath, const char *longFileName) {
  if (saveFontId == 0) return;
  FontSource *font = NULL;
  for (int i = 0; i < (int)fonts.size(); i++) {
    if (fonts[i]->id == saveFontId) {font = fonts[i]; break;}
  }
  if (font == NULL) return;
  if (font->data == NULL) return;
  if (font->data->size() == 0) return;
  FILE *out = createTempFile(shortPath,"wb");
  fwrite(&((*(font->data))[0]),1,font->data->size(),out);
  write_fclose(out);
  renameTempFile(shortPath, longFileName);
}

void loadGradientCurve(const char *shortPath, const char *longFileName) {
  String curves = getStringFromFile(shortPath, longFileName);
  stringToCurves(curves);
  shouldUpdateAll = true;
  loadedSomething();
}

void saveGradientCurve(const char *shortPath, const char *longFileName) {
  String curves = stringFromCurves();
  putStringToFile(curves, shortPath, longFileName);
  savedSomething();
}

void loadTilingAnim(const char *shortPath, const char *longFileName) {
  Layer *l = currentCanvas->getActiveLayer();
  if (l == NULL) return;
  if (l->toolInfo.tilingWidth <= 0) return;
  if (l->toolInfo.tilingHeight <= 0) return;
  int index0 = l->toolInfo.tilingAnimFirstFrame;
  RGBAIMAGEFROMFILE(img,shortPath,longFileName);
  if (img.data == NULL) return;
  if (img.data[0] != 0xff0000ff) {img.free(); return;}
  int th = img.height-1;
  int tw = img.width;
  for (int i = 1; i < tw; i++) {if (img.data[i] == 0xff0000ff) {tw = i; break;}}
  int count = img.width / tw;
  beforeUndoPoint();
  RGBAImage t;
  t.width = l->toolInfo.tilingWidth;
  t.height = l->toolInfo.tilingHeight;
  t.data = (unsigned int*)malloc(t.width*t.height*sizeof(unsigned int));
  for (int j = 0; j < count; j++) {
    for (int y = 0; y < t.height; y++) {
      for (int x = 0; x < t.width; x++) {
        unsigned int col = 0x00000000;
        if ((unsigned int)x < (unsigned int)tw && (unsigned int)y < (unsigned int)th) {
          int sx = x + j * tw;
          int sy = y + 1;
          if ((unsigned int)sx < (unsigned int)img.width && (unsigned int)sy < (unsigned int)img.height) {
            col = img.data[sx+sy*img.width];
          }
        }
        t.data[x+y*t.width] = col;
      }
    }
    int index = index0+j;
    putTilingAnimRGBAImage(t, l, index);
  }
  t.free();
  img.free();
  updatedPixels(l);
  afterUndoPoint();
  repaintLayer(l,true);
}

void saveTilingAnim(const char *shortPath, const char *longFileName) {
  Layer *l = currentCanvas->getActiveLayer();
  if (l == NULL) return;
  if (l->toolInfo.tilingWidth <= 0) return;
  if (l->toolInfo.tilingHeight <= 0) return;
  int index0 = l->toolInfo.tilingAnimFirstFrame;
  int indexN = l->toolInfo.tilingAnimLastFrame;
  int count = (indexN-index0)+1;
  if (count <= 0) return;
  RGBAImage img;
  img.width = l->toolInfo.tilingWidth * count;
  img.height = l->toolInfo.tilingHeight + 1;
  img.data = (unsigned int*)malloc(img.width*img.height*sizeof(unsigned int));

  for (int i = 0; i < count; i++) {
    RGBAImage t = getTilingAnimRGBAImage(l,i+index0);
    if (t.data == NULL) continue;
    if (t.width == l->toolInfo.tilingWidth && t.height == l->toolInfo.tilingHeight) {
      for (int x = 0; x < img.width; x++) {
        img.data[x] = (x % t.width) == 0 ? 0xff0000ff : 0x00000000;
      }
      for (int y = 0; y < t.height; y++) {
        for (int x = 0; x < t.width; x++) {
          int dx = x + i * l->toolInfo.tilingWidth;
          int dy = y + 1;
          if ((unsigned int)dx < (unsigned int)img.width && (unsigned int)dy < (unsigned int)img.height)
            img.data[dx+dy*img.width] = t.data[x+y*t.width];
        }
      }
    }
    t.free();
  }

  String tempName = getTempFileName(shortPath);
  img.savePNG(tempName.c_str());
  renameTempFile(shortPath, longFileName);

  img.free();
}

void loadTileMap(const char *shortPath, const char *longFileName) {
  Array<unsigned char> arr; getFileArray(&arr,String(shortPath)+String(longFileName));
  if (arr.empty()) return;
  Array<String> lines; getLines(lines, (const char *)&arr[0]);
  if (lines.size()<4) return;
  int tileCountX, tileCountY;
  sscanf(lines[1].c_str(),"%d,%d",&tileCountX,&tileCountY);
  if (tileCountX <= 0 || tileCountY <=0) return;
  if (tileCountY + 2 != (int)lines.size()) return;
  Layer *l = currentCanvas->getActiveLayer();
  if (l == NULL) return;
  if (l->type != LAYERTYPE_TILEMAP) return;
  beforeUndoPoint();
  l->setContentSize(tileCountX, tileCountY);
  for (int y = 0; y < tileCountY; y++) {
    String k = lines[3+y];
    int i = 0;
    for (int x = 0; x < tileCountX; x++) {
      String h = "";
      for (; i < (int)k.size(); i++) {
        if (k[i] == ',') {i++;break;}
        h += String::fromChar(k[i]);
      }
      int v = h.toInt();
      l->pixels[x+y*l->width] = (unsigned int)v;
    }
  }
  afterUndoPoint();
  shouldUpdateAll = true;
}

void saveTileMap(const char *shortPath, const char *longFileName) {
  Layer *l = currentCanvas->getActiveLayer();
  if (l == NULL) return;
  if (l->type != LAYERTYPE_TILEMAP) return;
  Layer *l2 = currentCanvas->getLayerById(l->tileSourceLayerId);
  if (l2 != NULL && l2->width > 0 && l2->height > 0 && l2->toolInfo.tilingWidth > 0 && l2->toolInfo.tilingHeight > 0) {
    FILE *out = createTempFile(shortPath,"w");
    fprintf(out,"\"%s\"\n",l2->name);
    fprintf(out,"%d,%d\n",l->width,l->height);
    for (int y = 0; y < l->height; y++) {
      fprintf(out,"\n");
      for (int x = 0; x < l->width; x++) {
        fprintf(out,"%d,",l->pixels[x+y*l->width]);
      }
    }
    write_fclose(out);
    renameTempFile(shortPath, longFileName);
  }
}

void getFilesOfFolder(Array<File> &ret, const String &folder) {
  ret.clear(); String f = dosFileName(fromLocalFileName(folder)); ret = dosGetFiles(f);
  for (int i = 0; i < (int)ret.size(); i++) {
    File &k = ret[i];
    bool invalid = (k.attributes & (DOS_ATTR_VOLID|DOS_ATTR_SUBDIR))!=0;
    if (k.name.name == "." || k.name.name == "..") invalid = true;
    if (invalid) {
      ret.erase(i,1);
      i--;
    }
  }
  sortFileNames(ret,0,false); // sort by filename (mostly there are numbers in the filenames included here)
}

extern int newWidth;
extern int newHeight;
extern char newLayerName[LAYERNAMEMAX];
void importFolder(const char *shortPath, const char *longFileName) {
  UNUSED(longFileName);
  Array<File> folder; getFilesOfFolder(folder,shortPath);
  if (!folder.empty()) {
    int pos = 0;
    for (int i = 0; i < (int)currentCanvas->layers.size(); i++) {
      if (currentCanvas->layers[i]->state.active || currentCanvas->layers[i]->state.selected) {pos = i; break;}
    }
    Layer *l = new Layer();
    l->init(newWidth,newHeight);
    l->setLayerPos(currentCanvas->canvasX0, currentCanvas->canvasY0);
    sprintf(l->name,newLayerName);
    currentCanvas->insertLayer(l,pos);
    currentCanvas->setActiveLayer(pos);
    shouldUpdateAll = true;
    int posX0 = 0;
    int posY0 = 0;
    int posX = posX0;
    int posY = posY0;
    int posMaxY = posY;
    for (int i2 = 0; i2 < (int)folder.size(); i2++) {
      Layer *l2 = loadImage(String(""),String(folder[i2].name.full));
      if (l2 != NULL) {
        if (posX + l2->width > l->width) {
          posX = posX0;
          posY = posMaxY;
        }
        if (posY + l2->height > l->height) {
          delete l2;
          break; // maybe put a message here
        }
        for (int y = 0; y < l2->height; y++) {
          for (int x = 0; x < l2->width; x++) {
            int dx = x + posX;
            int dy = y + posY;
            if ((unsigned int)dx < (unsigned int)l->width && (unsigned int)dy < (unsigned int)l->height) {
              l->pixels[dx+dy*l->width] = l2->pixels[x+y*l2->width];
            }
          }
        }
        posX += l2->width;
        if (posY + l2->height > posMaxY) posMaxY = posY + l2->height;
        delete l2;
      }
    }
  }
  loadedSomething();
}

void histogramMatch(const char *shortPath, const char *longFileName) {
  Layer *l = loadImage(String(shortPath), String(longFileName));
  if (l == NULL) return;
  if (l->width < 1 || l->height < 1) {delete l; return;}
  reverseLastLayerIdCountUp();
  filterHistogramMatching(l);
  delete l;
  loadedSomething();
}

void colorTransfer(const char *shortPath, const char *longFileName) {
  Layer *l = loadImage(String(shortPath), String(longFileName));
  if (l == NULL) return;
  if (l->width < 1 || l->height < 1) {delete l; return;}
  reverseLastLayerIdCountUp();
  filterColorTransfer(l);
  delete l;
  loadedSomething();
}

void histogramMatchingColored(const char *shortPath, const char *longFileName) {
  Layer *l = loadImage(String(shortPath), String(longFileName));
  if (l == NULL) return;
  if (l->width < 1 || l->height < 1) {delete l; return;}
  reverseLastLayerIdCountUp();
  filterHistogramMatchingColored(l);
  delete l;
  loadedSomething();
}

char *textToSave = NULL;
int textToSaveLength = 0;
String loadedText = "";

void saveText(const char *shortPath, const char *longFileName) {
  if (textToSave == NULL) return;
  FILE *out = createTempFile(shortPath,"w");
  fprintf(out,"%s",textToSave);
  write_fclose(out);
  renameTempFile(shortPath, longFileName);
  savedSomething();
  verifyFile(shortPath, longFileName, true);
}

void loadText(const char *shortPath, const char *longFileName) {
  loadedText = getStringFromFile(shortPath, longFileName);
  dialogCopyPasteLoadedText(true);
  loadedSomething();
}

void loadTextUTF8(const char *shortPath, const char *longFileName) {
  loadedText = getStringFromFile(shortPath, longFileName);
  if (loadedText.empty()) return;

  utf8_int8_t *here = (utf8_int8_t *)&loadedText[0];
  bool valid = utf8valid(here) == 0;
  if (!valid) return;

  size_t len = utf8len(here);

  int j = 0;
  char *there = textToSave;
  for (int i = 0; i < (int)len; i++) {
    utf8_int32_t codePoint  = 0;
    here = utf8codepoint(here,&codePoint);
    bool canAddDach = j <= textToSaveLength-5-1; // -1 for the 0
    bool canAddOne = j <= textToSaveLength-1-1;
    if (codePoint == 0) {
      if (!canAddDach) break;
      int a1 = (codePoint/0x1000) & 15; int a2 = (codePoint/0x100) & 15; int a3 = (codePoint/0x10) & 15; int a4 = codePoint & 15;
      sprintf(there,"^%01x%01x%01x%01x",a1,a2,a3,a4);
      there += 5;
      continue;
    }
    if (codePoint >= 256 && codePoint < 0x10000) {
      if (!canAddDach) break;
      int a1 = (codePoint/0x1000) & 15; int a2 = (codePoint/0x100) & 15; int a3 = (codePoint/0x10) & 15; int a4 = codePoint & 15;
      sprintf(there,"^%01x%01x%01x%01x",a1,a2,a3,a4);
      there += 5;
      continue;
    }
    if (codePoint >= 0x10000) codePoint = '?';
    if (!canAddOne) break;
    sprintf(there,"%c",(unsigned char)(codePoint & 255));
    there++;
  }
  loadedSomething();
}

void loadLUT(const char *shortPath, const char *longFileName) {
  Layer *l = currentCanvas->getActiveLayer(); 
  if (l == NULL) return;

  String text2 = getStringFromFile(shortPath, longFileName);
  if (!text2.empty()) {
    int len = text2.length();
    char *text = text2.c_str();
    String line = "";
    if (l->colorTransform.lut == NULL) l->colorTransform.lut = new Array<float>();
    int currentEntry = 0;
    int lutSize = 0;
    float *dest = NULL;
    initStatusBar();
    for (int i = 0; i < len; i++) {
      if ((len > 10) && ((i % (len/10)) == 0)) updateStatusBar();
      char c = text[i];
      if (c == 0x0d || c == 0x0a) {
        if (!line.empty()) {
          char d = line[0];
          if (d == 'D') {
            // DOMAIN_MIN
            // DOMAIN_MAX
            // not handled currently
          }
          if (d == 'L' && (int)line.length() > (int)strlen("LUT_3D_SIZE")) {
            int s = -1;
            if (line[4] == '3' && sscanf(&(line.c_str()[strlen("LUT_3D_SIZE")]),"%d",&s)==1) { // if the lut is too big this will most probably crash
              if (s>0 && s < 258) {
                l->colorTransform.lutRSize = s;
                l->colorTransform.lutGSize = s;
                l->colorTransform.lutBSize = s;
                lutSize = s*s*s*3;
                currentEntry = 0;
                Templated<float>::arrayResize(*l->colorTransform.lut,lutSize);
                dest = &((*l->colorTransform.lut)[0]);
              }
            }
          }
          if (d >= '0' && d <= '9') {
            float r=0,g=0,b=0;
            if (sscanf(line.c_str(), "%f %f %f", &r, &g, &b) == 3) {
              if (currentEntry + 3 <= lutSize) {
                if (dest != NULL) {
                  *dest++ = r;
                  *dest++ = g;
                  *dest++ = b;
                }
                currentEntry += 3;
              } else {
                break;
              }
            }
          }
        }
        line = "";      
        if (i < len-1 && (c == 0x0d && text[i+1]==0x0a)) {i++;}
        if (i < len-1 && (c == 0x0a && text[i+1]==0x0d)) {i++;}
        continue;
      }
      line += String::fromChar(c);
    }
  }
  shouldUpdateAll = true;
}

void loadCalibration(const char *shortPath, const char *longFileName) {
  Array<unsigned char> arr;
  getFileArray(&arr,String(shortPath)+String(longFileName));
  if (!arr.empty()) {
    const char *str = (char*)&arr[0];
    Array<String> lines; getLines(lines, str);
    if ((int)lines.size() >= 4) {
      sscanf(lines[0].c_str(),"%f", &monitorGamma);
      sscanf(lines[1].c_str(),"%f %f", &monitorMin[0], &monitorMax[0]);
      sscanf(lines[2].c_str(),"%f %f", &monitorMin[1], &monitorMax[1]);
      sscanf(lines[3].c_str(),"%f %f", &monitorMin[2], &monitorMax[2]);
      loadedSomething();
    }
  }
  reGenMonitorGamma();
  shouldUpdateAll = true;
}

void saveCalibration(const char *shortPath, const char *longFileName) {
  FILE *out = createTempFile(shortPath,"w");
  fprintf(out,"%f\n",monitorGamma);
  fprintf(out,"%f %f\n",monitorMin[0],monitorMax[0]);
  fprintf(out,"%f %f\n",monitorMin[1],monitorMax[1]);
  fprintf(out,"%f %f\n",monitorMin[2],monitorMax[2]);
  write_fclose(out);
  renameTempFile(shortPath, longFileName);
  verifyFile(shortPath, longFileName, true);
  savedSomething();
}

Layer *loadImage(const String &filePath, const String &fileName) {
  Layer *ret = NULL;
  RGBAIMAGEFROMFILE(img,filePath,fileName);
  if (img.data == NULL) {
    if (toLower(getExtension(fileName)) == ".svg") {
      String fullFileName = shortFileName(dosFileName(String(filePath)+String(fileName)));
      img = getSVGImage(fullFileName,1);
    }
    if (toLower(getExtension(fileName)) == ".pcx") {
      String fullFileName = shortFileName(dosFileName(String(filePath)+String(fileName)));
      loadPCX(fullFileName.c_str(),(PCXLBM_U32**)&img.data,(PCXLBM_U32*)&img.width,(PCXLBM_U32*)&img.height);
    }
    if (toLower(getExtension(fileName)) == ".lbm") {
      String fullFileName = shortFileName(dosFileName(String(filePath)+String(fileName)));
      loadLBM(fullFileName.c_str(),(PCXLBM_U32**)&img.data,(PCXLBM_U32*)&img.width,(PCXLBM_U32*)&img.height);
    }
  }

  if (img.data == NULL) {
    String k = toLower(getExtension(fileName));
    if (k == ".wyp" || k.startsWith(".w")) {
      Array<unsigned char> array;
      if (readZippedFile(filePath.c_str(), fileName.c_str(), "image.png", array)) {
        img = RGBAImage::fromMemory(&array[0],(unsigned int)array.size());
      }
    }
  }
  if (img.data != NULL) {
    ret = new Layer();
    ret->init(img.width,img.height);
    memcpy(ret->pixels,img.data,ret->width*ret->height*sizeof(unsigned int));
    img.free();
  }
  loadedSomething();
  return ret;
}

Layer *loadThumb(const String &filePath, const String &fileName) {
  Layer *ret = NULL;
  RGBAImage img;
  String k = toLower(getExtension(fileName));
  if (k == ".wyp" || k.startsWith(".w")) {
    Array<unsigned char> array;
    if (readZippedFile(filePath.c_str(), fileName.c_str(), "thumb.png", array)) {
      img = RGBAImage::fromMemory(&array[0],(unsigned int)array.size());
    }
  }
  if (img.data != NULL) {
    ret = new Layer();
    ret->init(img.width,img.height);
    memcpy(ret->pixels,img.data,ret->width*ret->height*sizeof(unsigned int));
    img.free();
  }
  loadedSomething();
  return ret;
}

double updateToolTip(unsigned int *rgba, int width, int height, const char *path, const char *fileName) {
  Layer *l = loadImage(String(path), String(fileName));
  if (l == NULL) {
    l = loadThumb(String(path), String(fileName));
  }

  if (l == NULL) {
    if (getExtension(toLower(fileName)) == ".ttf") {
      String fullFileName = shortFileName(dosFileName(String(path)+String(fileName)));
      Array<unsigned char> *arr = new Array<unsigned char>();
      getFileArray(arr, fullFileName);
      if (!arr->empty()) {
        l = getFontLayer("AB", (float)height/2, arr); // this implicitely deletes arr
      } else {
        delete arr;
      }
    }
  }
  if (l != NULL && l->width > 0 && l->height > 0) {
    reverseLastLayerIdCountUp(); // needed here
    for (int y = 0; y < height; y++) {
      for (int x = 0; x < width; x++) {
        rgba[x+y*width] = l->pixels[x*l->width/width + y*l->height/height * l->width];
      }
    }
    double aspect = (double)l->width/l->height;
    delete l;
    return aspect;
  }
  return 0;
}

bool writePalettedTGA(const char *shortPath, const char *longFileName, int width, int height, const unsigned char *pixels, const Array<unsigned int> &palette) {
  FILE *out = createTempFile(shortPath,"wb");
  if (out == NULL) return false;
  int xOfs = 0;
  int yOfs = 0;
  unsigned char header[18] = {
    0, // ID length (a string after the header
    1, // has color map
    1, // image type = uncompressed color map
    0,0, // first color map index
    (unsigned char)(palette.size() & 255),(unsigned char)(palette.size()/256), // color map length 
    24, // rgb palette
    (unsigned char)(xOfs & 255),(unsigned char)(xOfs/256),(unsigned char)(yOfs & 255),(unsigned char)(yOfs/256), // x and y origins
    (unsigned char)(width & 0xff),(unsigned char)(width/256),
    (unsigned char)(height & 0xff),(unsigned char)(height/256),
    8, // 8 bits per pixel
    0, // image descriptor
  };
  fwrite(header,1,18,out);
  for (int i = 0; i < (int)palette.size(); i++) {
    for (int j = 3-1; j >= 0; j--) {unsigned char c = (unsigned char)((palette[i]>>(j*8)) & 255); fwrite(&c,1,1,out);}
  }
  for (int y = height-1; y >= 0; y--) {
    fwrite(&pixels[y*width],1,width,out);
  }
  write_fclose(out);
  renameTempFile(shortPath, longFileName);
  verifyFile(shortPath, longFileName,true);
  return true;
}

void exportTGA(const char *shortPath, const char *longFileName) {
  Array<unsigned int> palette2; palette2.resize(palette.size()); for (int j = 0; j < (int)palette2.size(); j++) palette2[j] = getUIntColor(palette[j]);
  if (palette2.size()>256) return;

  Layer *l = currentCanvas->getSelectionAsLayer(false,true,true);
  if (l == NULL) return;
  l->bakeMagic(false);
  l->colorTransform.useTransparentColor = false; 
  l->colorTransform.useColorTransform = false; 
  l->colorTransform.useLut = false; 
  l->colorTransform.usePosterize = false; 
  l->colorTransform.useThreshold = false; 
  l->colorTransform.useQuantization = false;
  l->quantize(palette2); // quantize also checks for bake magics
  unsigned char *pixels = new unsigned char[l->width*l->height];
  for (int i = 0; i < l->width * l->height; i++) {
    unsigned char c = 0;
    unsigned int col = l->pixels[i];
    for (int j = 0; j < (int)palette2.size(); j++) {
      if (palette2[j] == col) {
        c = (unsigned char)j;
        break;
      }
    }
    pixels[i] = c;
  }
  writePalettedTGA(shortPath, longFileName, l->width, l->height, pixels, palette2);
  delete l;
  delete pixels;
}

bool getPaletteFromTGA(Array<unsigned int> &palette2, const String &dosFileName_) {
  palette2.clear(); String fullFileName = shortFileName(dosFileName_); String extension = toLower(getExtension(fullFileName));
  if (extension != ".tga") return false;
  FILE *in = fopen(fullFileName.c_str(),"rb");
  if (in == NULL) return false;
  unsigned char header[18] = {
    0, // ID length (a string after the header
    0, // has color map
    0, // image type = uncompressed color map
    0,0, // first color map index
    0,0, // color map length 
    0, // palette bits
    0,0,0,0, // x and y origins
    0,0, // width
    0,0, // height
    0, // bits per pixel
    0, // image descriptor
  };
  if (fread(header,1,18,in) != 18) {fclose(in); return false;}
  int idLength = (int)header[0];
  int hasColorMap = (int)header[1];
  int imageBits = (int)header[16];
  //int imageType = (int)header[2]; // not needed
  int colorCount = (int)header[5]+(int)header[6]*256;
  int colorBits = (int)header[7];
  if (imageBits > 8) {fclose(in); return false;}
  if (colorBits == 0 || colorBits > 32 || colorBits/8*8 != colorBits) {fclose(in); return false;}
  if (hasColorMap != 1) {fclose(in); return false;}
  if (colorCount > 256) {fclose(in); return false;}
  fseek(in,ftell(in)+idLength,SEEK_SET); // overjump id
  for (int i = 0; i < colorCount; i++) {
    unsigned int col = 0;
    unsigned int read[4];
    for (int j = 0; j < colorBits/8; j++) {
      unsigned char c = 0; fread(&c,1,1,in); read[j] = c;
    }
    switch(colorBits) {
    case 16: {int r = ((read[1]>>2) & 31)*8; int g = (((read[1] & 3) << 3)+(read[0]>>5))*8; int b = (read[0] & 31)*8; col = r|(g<<8)|(b<<16)|0xff000000;} break;
    case 24: {col = read[2]|(read[1]<<8)|(read[0]<<16)|0xff000000;} break;
    case 32: {col = read[2]|(read[1]<<8)|(read[0]<<16)|(read[3]<<24);} break;
    }
    palette2.push_back(col);
  }
  fclose(in);
  return true;
}

bool getPaletteFromPCX(Array<unsigned int> &palette2, const String &dosFileName_) {
  palette2.clear(); String fullFileName = shortFileName(dosFileName_); String extension = toLower(getExtension(fullFileName));
  if (extension != ".pcx") return false;
  RGBAImage img; PCXLBM_U32 *getPalette = NULL; PCXLBM_S32 getPaletteSize = 0;
  loadPCX(fullFileName.c_str(),(PCXLBM_U32**)&img.data,(PCXLBM_U32*)&img.width,(PCXLBM_U32*)&img.height, &getPalette, &getPaletteSize);
  if (img.data != NULL) {
    img.free();
    if (getPalette != NULL && getPaletteSize > 0 && getPaletteSize <= 256) {
      palette2.resize(getPaletteSize); memcpy(&palette2[0], getPalette, palette2.size() * sizeof(unsigned int));
      return true;
    }
  }
  return false;
}

bool getPaletteFromLBM(Array<unsigned int> &palette2, const String &dosFileName_) {
  palette2.clear(); String fullFileName = shortFileName(dosFileName_); String extension = toLower(getExtension(fullFileName));
  if (extension != ".lbm") return false;
  RGBAImage img; PCXLBM_U32 *getPalette = NULL; PCXLBM_S32 getPaletteSize = 0;
  loadLBM(fullFileName.c_str(),(PCXLBM_U32**)&img.data,(PCXLBM_U32*)&img.width,(PCXLBM_U32*)&img.height, &getPalette, &getPaletteSize);
  if (img.data != NULL) {
    img.free();
    if (getPalette != NULL && getPaletteSize > 0 && getPaletteSize <= 256) {
      palette2.resize(getPaletteSize); memcpy(&palette2[0], getPalette, palette2.size() * sizeof(unsigned int));
      return true;
    }
  }
  return false;
}

bool paletteFromPictureLoad(Array<unsigned int> &dest, const char *shortPath, const char *longFileName) {
  bool paletteFound = false; dest.clear();
  String dosFileName_ = dosFileName(String(shortPath)+String(longFileName));
  if (!paletteFound) paletteFound = getPaletteFromTGA(dest, dosFileName_);
  if (!paletteFound) paletteFound = getPaletteFromPCX(dest, dosFileName_);
  if (!paletteFound) paletteFound = getPaletteFromLBM(dest, dosFileName_);
  return paletteFound;
}

void paletteFromPicture(const char *shortPath, const char *longFileName) {
  Array<unsigned int> palette2; if (!paletteFromPictureLoad(palette2, shortPath, longFileName)) return;
  loadedSomething();
  palette.resize(palette2.size()); for (int i2 = 0; i2 < (int)palette2.size(); i2++) palette[i2] = getImVec4Color(palette2[i2]);
  showPalette = true;
}

FileInfo currentFileInfo;
void fileInfo(const char *shortPath, const char *longFileName) {
  String fullName = String(shortPath) + longFileName;

  FILE *in = fopen(dosFileName(shortFileName(dosFileName(fullName))).c_str(),"rb");
  if (in != NULL) {
    currentFileInfo.fileName = getName(fullName);
    currentFileInfo.fileExtension = getExtension(fullName);
    currentFileInfo.filePath = getPath(fullName);
    fseek(in, 0, SEEK_END); currentFileInfo.fileSize = (int)ftell(in);

    // get checksum
    bool loadError = false;
    struct md5_context context; struct md5_digest digest; md5_init(&context);
    fseek(in, 0, SEEK_SET);
    Array<unsigned char> portion; int ps = 65536*4; initStatusBar();
    for (int i = 0; i < (int)currentFileInfo.fileSize; i += ps) {
      int portionSize = ps; if (i + portionSize > currentFileInfo.fileSize) portionSize = currentFileInfo.fileSize - i;
      if (portionSize > 0) {
        portion.resize(portionSize); int loaded = fread(&portion[0],1,portion.size(),in); if (loaded != (int)portion.size()) loadError = true;
        md5_update(&context, &portion[0], (unsigned int)portion.size());
        if (updateStatusBar()) {loadError = true; break;}
      }
    }
    fclose(in);
    md5_finalize(&context, &digest);
    if (loadError) memset(&digest,0,sizeof(digest));
    String md5Checksum; md5Checksum.resize(sizeof(digest)*2 + 1); for(int j=0; j<(int)sizeof(digest); j++) sprintf(&md5Checksum[j*2], "%2.2x", digest.bytes[j]);
    currentFileInfo.md5Checksum = md5Checksum;
    currentFileInfo.loadError = loadError;

    FileTime ft = dosGetFileTime(dosFileName(shortFileName(dosFileName(fullName))));
    currentFileInfo.fileModificationDate = String::fromInt(ft.day) + "." + String::fromInt(ft.month) + "." + String::fromInt(ft.year);
    currentFileInfo.fileModificationDate += " " + String::fromInt(ft.hour & 31) + "h:" + String::fromInt(ft.minute) + "m:" + String::fromInt(ft.second)+"s";

    currentFileInfo.isImage = false;
    currentFileInfo.imageWidth = 0;
    currentFileInfo.imageHeight = 0;
    currentFileInfo.paletteSize = 0;

    Layer *l = loadImage(String(shortPath), String(longFileName));
    if (l != NULL) {
      // maybe a reverse last layer id count up is necessary
      currentFileInfo.isImage = true;
      currentFileInfo.imageWidth = l->width;
      currentFileInfo.imageHeight = l->height;
      Array<unsigned int> palette2; bool hasPalette = paletteFromPictureLoad(palette2, shortPath, longFileName);
      currentFileInfo.paletteSize = hasPalette ? (int)palette2.size() : 0;
      delete l;
    }

    dialogFileInfo(true);
  }
}

void findFile(const char *shortPath, const char *longFileName) {
    dialogFindFile(true, shortPath, longFileName);
}

Array<char> editText;
String editTextFileName = "";

void editTextFile(const char *shortPath, const char *longFileName) {
  editText.clear();
  String fullFileName = shortFileName(dosFileName(String(shortPath)+String(longFileName)));
  editTextFileName = dosFileName(fullFileName);
  FILE *in = fopen(editTextFileName.c_str(),"rb");
  if (in != NULL) {
    fseek(in,0,SEEK_END);
    int fileSize = ftell(in);
    fseek(in,0,SEEK_SET);
    editText.resize(MAXEDITTEXTSIZE+1); editText.fill(0);
    if (fileSize > MAXEDITTEXTSIZE-1) fileSize = MAXEDITTEXTSIZE-1;
    fread(&editText[0],1,fileSize,in);
    fclose(in);
    int write = 0;
    for (int read = 0; read < fileSize; read++) {
      char c = editText[read];
      if (c == 0x0d || c == 0x0a) {
        if (read + 1 < fileSize) {
          char c2= editText[read+1];
          if (c == 0x0d && c2 == 0x0a) read++;
          if (c == 0x0a && c2 == 0x0d) read++;
        }
        c = '\n';
      } else if (c < 0x20 || ((unsigned char)c) >= 128) c = '?'; 
      editText[write] = c; write++;
    }
    editText[write] =0;
    dialogEditTextFile(true);
  }
}

void saveEditedText() {
  if (editText.empty()) return;
  FILE *out = fopen(editTextFileName.c_str(),"w");
  if (out != NULL) {
    fprintf(out,"%s",&editText[0]);
    fclose(out);
  }
}

#define S_SETTINGS()\
  S_BOOL("useUndo",useUndo);\
  S_FLOAT("lumaR",luminanceValues[0]);\
  S_FLOAT("lumaG",luminanceValues[1]);\
  S_FLOAT("lumaB",luminanceValues[2]);\
  S_NAME("author",defaultCanvasAuthor,PICTURENAMEMAX);\
  S_STRING("comment",defaultCanvasComment);\
  S_DOUBLE("pixelSizeX",defaultCanvasPixelSizeX);\
  S_DOUBLE("pixelSizeY",defaultCanvasPixelSizeY);\
  S_DOUBLE("canvasAngle",defaultCanvasRotation);\
  S_BOOL("gridOn",defaultCanvasGridOn);\
  S_INT("gridSX",defaultCanvasGridStepX);\
  S_INT("gridSY",defaultCanvasGridStepY);\
  S_INT("gridOX",defaultCanvasGridOffsetX);\
  S_INT("gridOY",defaultCanvasGridOffsetY);\
  S_BOOL("keepOutline",outlineAlways);\
  S_BOOL("rulersOn",rulersOn);\
  S_BOOL("infoOn",layerInfoOn);\
  S_BOOL("alphaPattern",transparencyFixed);\
  S_BOOL("visibleUndo",visibleUndo);\
  S_BOOL("visibleLayerSwitch",visibleLayerSwitch);\
  S_BOOL("fittingButtonAnim",showSomethingToFitAnim);\
  S_BOOL("oldColorWheel",alternativeColorWheel);\
  S_BOOL("skinToneMarker",showSkinTone);

bool serializeSettings(bool save, String *string) {
  STARTSERIALIZATION(save);
  if (error) {return false;}
  S_SETTINGS();
  FINISHSERIALIZATION();
  return true;
}

String settingsFileName;
void loadSettings(const char *shortPath, const char *longFileName) {
  String string = getStringFromFile(shortPath,longFileName);
  if (!string.empty()) {
    settingsFileName = String(shortPath)+String(longFileName);
    serializeSettings(false, &string);
  }
  loadedSomething();
  shouldUpdateAll = true; // for regen
}

void saveSettings(const char *shortPath, const char *longFileName) {
  settingsFileName = String(shortPath)+String(longFileName);
  String string; serializeSettings(true, &string);
  putStringToFile(string, shortPath,longFileName);
  savedSomething();
}
