#pragma once
#include "3ds.h"
typedef struct { u16 width, height; int id; } Tex3DS_SubTexture;
typedef struct { const Tex3DS_SubTexture *subtex; } C2D_Image;
typedef struct { u32 col; } C2D_ImageTint;
typedef struct { const char *s; } C2D_Text;
typedef int C3D_RenderTarget;
typedef int *C2D_SpriteSheet, *C2D_Font, *C2D_TextBuf;
enum { GFX_TOP, GFX_BOTTOM, GFX_LEFT };
enum { C2D_WithColor = 1, C2D_AlignCenter = 2, C2D_WordWrap = 4 };
#define C2D_Color32(r, g, b, a) ((u32)(r) | (u32)(g) << 8 | (u32)(b) << 16 | (u32)(a) << 24)
#define C3D_DEFAULT_CMDBUF_SIZE 0
#define C2D_DEFAULT_MAX_OBJECTS 0
#define C3D_FRAME_SYNCDRAW 0
#define C3D_Init(x) ((void)0)
#define C2D_Init(x) ((void)0)
#define C2D_Prepare() ((void)0)
#define C2D_Fini() ((void)0)
#define C3D_Fini() ((void)0)
#define C3D_FrameBegin(x) ((void)0)
#define C2D_TextOptimize(t) ((void)0)
#define C2D_TextBufClear(b) webTextClear()
#define C2D_TextBufDelete(b) ((void)0)
#define C2D_FontFree(f) ((void)0)
#define C2D_SpriteSheetFree(s) ((void)0)
extern int webDummy;
#define C2D_TextBufNew(n) (&webDummy)
#define C2D_FontLoad(p) (&webDummy)
#define C2D_SpriteSheetLoad(p) (&webDummy)
C3D_RenderTarget *C2D_CreateScreenTarget(int screen, int side);
void C2D_TargetClear(C3D_RenderTarget *t, u32 col);
void C2D_SceneBegin(C3D_RenderTarget *t);
void C3D_FrameEnd(int flags);
void C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 c);
void C2D_DrawCircleSolid(float x, float y, float z, float r, u32 c);
void C2D_DrawTriangle(float x0, float y0, u32 c0, float x1, float y1, u32 c1, float x2, float y2, u32 c2, float z);
C2D_Image C2D_SpriteSheetGetImage(C2D_SpriteSheet s, int i);
void C2D_DrawImageAt(C2D_Image im, float x, float y, float z, const C2D_ImageTint *t, float sx, float sy);
static inline void C2D_PlainImageTint(C2D_ImageTint *t, u32 col, float blend) { (void)blend; t->col = col; }
void webTextClear(void);
void C2D_TextFontParse(C2D_Text *t, C2D_Font f, C2D_TextBuf b, const char *s);
void C2D_TextGetDimensions(const C2D_Text *t, float sx, float sy, float *w, float *h);
void C2D_DrawText(const C2D_Text *t, u32 flags, float x, float y, float z, float sx, double sy, ...);
