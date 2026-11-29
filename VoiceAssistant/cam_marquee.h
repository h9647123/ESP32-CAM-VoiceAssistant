#pragma once
#include <new>
// Pixel scrolling keeps UTF-8 glyphs intact. Overflowing text loops left with
// a short space between copies; fitting text stays still.
struct CamMarquee { String text; uint32_t began=0; int measured=-1; };
static CamMarquee camMarquees[16];
static uint32_t camMarqueeActiveUntil=0;
static String camFooterMarqueeText;
// Sample twice per pixel step. A 40 ms poll skips pixels at the 32 ms/px
// travel speed; assigning last=now also accumulates main-loop delay. Keep a
// fixed phase, and skip missed samples after a stall instead of bursting frames.
static bool camMarqueeFrameDue(uint32_t now,uint32_t& last) {
  constexpr uint32_t sampleMs=16;
  const uint32_t elapsed=now-last;
  if(elapsed<sampleMs)return false;
  last=now-elapsed%sampleMs;
  return true;
}
static int camMarqueeOffset(unsigned slot,const String& text,int width,lgfx::LGFXBase& canvas) {
  auto& state=camMarquees[slot%16];const uint32_t now=millis();
  if(state.text!=text){state.text=text;state.began=now;state.measured=canvas.textWidth(text);}
  const int overflow=state.measured-width;
  if(overflow<=0)return 0;
  camMarqueeActiveUntil=now+250;
  const uint32_t period=uint32_t(state.measured+16);
  return int(((now-state.began)/32)%period);
}

#if defined(ARDUINO_ARCH_ESP32)
struct CamMarqueePaint {
  lgfx::LGFXBase* canvas=nullptr;const lgfx::IFont* font=nullptr;
  lgfx::TextStyle style;int x=0,y=0,width=0,offset=0,left=0,top=0,right=0,bottom=0;bool center=false;
#if defined(ESP32)
  LGFX_Sprite* raster=nullptr;String rasterText;const lgfx::IFont* rasterFont=nullptr;
  lgfx::TextStyle rasterStyle;int rasterWidth=0;
#endif
};
static CamMarqueePaint camMarqueePaints[16];
static void camMarqueeClear(lgfx::LGFXBase& canvas) {
  for(auto& p:camMarqueePaints)if(p.canvas==&canvas)p.canvas=nullptr;
}
#endif
static void camDrawMarquee(lgfx::LGFXBase& canvas,int x,int y,int width,const String& text,unsigned slot,bool center=false) {
  const int offset=camMarqueeOffset(slot,text,width,canvas);
  int32_t cx,cy,cw,ch;canvas.getClipRect(&cx,&cy,&cw,&ch);
  const int left=max<int>(x,cx),top=max<int>(y,cy);
  const int right=min<int>(x+width,cx+cw),bottom=min<int>(y+16,cy+ch);
#if defined(ARDUINO_ARCH_ESP32)
  auto& paint=camMarqueePaints[slot%16];paint.canvas=&canvas;paint.font=canvas.getFont();paint.style=canvas.getTextStyle();
  paint.x=x;paint.y=y;paint.width=width;paint.offset=offset;paint.center=center;
  paint.left=left;paint.top=top;paint.right=right;paint.bottom=bottom;
#endif
  if(right>left && bottom>top){
    canvas.setClipRect(left,top,right-left,bottom-top);
    canvas.setCursor(x-offset+(center?max<int>(0,(width-canvas.textWidth(text))/2):0),y);canvas.print(text);
    if(camMarquees[slot%16].measured>width) {
      canvas.setCursor(x-offset+camMarquees[slot%16].measured+16,y);canvas.print(text);
    }
  }
  canvas.setClipRect(cx,cy,cw,ch);
}

#if defined(ARDUINO_ARCH_ESP32)
// Repaint and transfer changed text strips only. No menu reconstruction or full
// frame push at every animation tick; endpoints generate no display traffic.
static void camMarqueeTick(LGFX_Sprite& sprite,int screenY) {
  auto oldStyle=sprite.getTextStyle();auto* oldFont=sprite.getFont();
  int32_t cx,cy,cw,ch;sprite.getClipRect(&cx,&cy,&cw,&ch);
  int32_t tx,ty,tw,th;tft.getClipRect(&tx,&ty,&tw,&th);
  for(unsigned i=0;i<16;++i) {
    auto& p=camMarqueePaints[i];if(p.canvas!=&sprite || p.right<=p.left || p.bottom<=p.top)continue;
    const int offset=camMarqueeOffset(i,camMarquees[i].text,p.width,sprite);
    if(offset==p.offset)continue;p.offset=offset;
    sprite.setFont(p.font);sprite.setTextStyle(p.style);sprite.setClipRect(p.left,p.top,p.right-p.left,p.bottom-p.top);
    sprite.fillRect(p.left,p.top,p.right-p.left,p.bottom-p.top,lgfx::rgb888_t(p.style.back_rgb888));
#if defined(ESP32)
    // Cache the whole text strip once in PSRAM. Clipped printing still decodes
    // every offscreen glyph; a long English diagnostic was redrawn each tick.
    const int measured=camMarquees[i].measured;
    if(measured>0 && measured<=2048) {
      if(!p.raster) {
        void* storage=heap_caps_malloc(sizeof(LGFX_Sprite),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(storage)p.raster=new(storage) LGFX_Sprite;
      }
      if(p.raster && (p.rasterText!=camMarquees[i].text || p.rasterFont!=p.font ||
          memcmp(&p.rasterStyle,&p.style,sizeof(p.style)) || p.rasterWidth!=measured)) {
        if(p.rasterWidth!=measured) {
          p.raster->deleteSprite();p.raster->setPsram(true);p.raster->setColorDepth(16);
          p.rasterWidth=p.raster->createSprite(measured,16)?measured:0;
        }
        if(p.rasterWidth) {
          p.raster->setFont(p.font);p.raster->setTextStyle(p.style);p.raster->setTextWrap(false);
          p.raster->fillRect(0,0,measured,16,lgfx::rgb888_t(p.style.back_rgb888));
          p.raster->setCursor(0,0);p.raster->print(camMarquees[i].text);
          p.rasterText=camMarquees[i].text;p.rasterFont=p.font;p.rasterStyle=p.style;
        }
      }
      if(p.raster && p.rasterWidth==measured) {
        p.raster->pushSprite(&sprite,p.x-offset,p.y);
        p.raster->pushSprite(&sprite,p.x-offset+measured+16,p.y);
      } else {
        sprite.setCursor(p.x-offset,p.y);sprite.print(camMarquees[i].text);
        sprite.setCursor(p.x-offset+measured+16,p.y);sprite.print(camMarquees[i].text);
      }
    } else
#endif
    {
    sprite.setCursor(p.x-offset+(p.center?max<int>(0,(p.width-camMarquees[i].measured)/2):0),p.y);
    sprite.print(camMarquees[i].text);
    sprite.setCursor(p.x-offset+camMarquees[i].measured+16,p.y);sprite.print(camMarquees[i].text);
    }
    tft.setClipRect(p.left,p.top+screenY,p.right-p.left,p.bottom-p.top);sprite.pushSprite(0,screenY);
  }
  sprite.setClipRect(cx,cy,cw,ch);sprite.setFont(oldFont);sprite.setTextStyle(oldStyle);tft.setClipRect(tx,ty,tw,th);
}
#endif
