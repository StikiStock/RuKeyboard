from pathlib import Path
common = r'''
#include <stdio.h>
static void save(HDC dc, HBITMAP image, const char *path, int w, int h) {
    BITMAPINFO b = {0};
    b.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    b.bmiHeader.biWidth = w;
    b.bmiHeader.biHeight = h;
    b.bmiHeader.biPlanes = 1;
    b.bmiHeader.biBitCount = 32;
    DWORD size = w*h*4;
    BITMAPFILEHEADER f = {0};
    f.bfType=0x4d42;
    f.bfOffBits = sizeof(f) + sizeof(BITMAPINFOHEADER);
    f.bfSize = f.bfOffBits + size;
    void *buf = calloc(1,size);
    if (!GetDIBits(dc,image,0,h,buf,&b,DIB_RGB_COLORS)) ExitProcess(3);
    FILE *out = fopen(path,"wb");
    if (!out) ExitProcess(4);
    fwrite(&f,1,sizeof(f),out);
    fwrite(&b.bmiHeader,1,sizeof(BITMAPINFOHEADER),out);
    fwrite(buf,1,size,out);
    fclose(out);
    free(buf);
}
static const char *destination;
'''
p=Path("keyboard.c")
s=p.read_text(encoding="utf-8").replace("CLEARTYPE_QUALITY","ANTIALIASED_QUALITY")
s=s.replace("static void paint(HWND h) {",common+"\nstatic void paint(HWND h) {")
s=s.replace("HDC dst = BeginPaint(h, &ps);","HDC dst = GetDC(NULL);").replace("GetClientRect(h, &client);\n    int w = client.right, ht = client.bottom;","client = (RECT){0,0,704,250}; ps.rcPaint = client;\n    int w = client.right, ht = client.bottom;")
s=s.replace("CreateCompatibleBitmap(dst, dw, dh);","CreateCompatibleBitmap(dst, dw*3, dh*3); SetMapMode(dc,MM_ANISOTROPIC); SetWindowExtEx(dc,1,1,NULL); SetViewportExtEx(dc,3,3,NULL);")
s=s.replace("BitBlt(dst, dirty.left, dirty.top, dw, dh, dc, 0, 0, SRCCOPY);","SetMapMode(dc,MM_TEXT);")
s=s.replace("SelectObject(dc, old);\n    DeleteObject(bmp);\n    DeleteDC(dc);\n    EndPaint(h, &ps);","SelectObject(dc,old); save(dst,bmp,destination,3*dw,3*dh); DeleteObject(bmp); DeleteDC(dc); ReleaseDC(NULL,dst);")
s=s.replace("static DWORD toolbar[3][28 * 28], backspace[48 * 48];","d *= 3; static DWORD toolbar[3][84 * 84], backspace[144 * 144];")
s=s.replace("SetDIBitsToDevice(dc, (r.left + r.right - d) / 2, (r.top + r.bottom - d) / 2, d, d, 0, 0, 0, d,\n                      pixels, &b, DIB_RGB_COLORS);","StretchDIBits(dc, (r.left+r.right-d/3)/2,(r.top+r.bottom-d/3)/2,d/3,d/3,0,0,d,d,pixels,&b,DIB_RGB_COLORS,SRCCOPY);")
s=s.replace("iconAt(d, variant);","iconAt(d*3, variant);")
s=s.replace("if (headerIcon)\n        DrawIconEx(dc, pad, 5, headerIcon, d, d, 0, NULL, DI_NORMAL);","if (headerIcon) { int state=SaveDC(dc); SetMapMode(dc,MM_TEXT); DrawIconEx(dc, pad*3, 15, headerIcon, d*3, d*3, 0, NULL, DI_NORMAL); RestoreDC(dc,state); }")
s=s.replace("static void drawBadge(HDC", "static void dot(HDC dc,int x,int y,COLORREF color){fill(dc,(RECT){x,y,x+1,y+1},color);}\nstatic void drawBadge(HDC").replace("SetPixelV(dc, r.","dot(dc, r.")
s=s.replace("HGDIOBJ prev = SelectObject(dc, GetStockObject(DC_PEN));","HPEN pen=CreatePen(PS_SOLID,1,fg); HGDIOBJ prev=SelectObject(dc,pen);").replace("SelectObject(dc, prev);\n        } else if (k.action == BACK)","SelectObject(dc, prev); DeleteObject(pen);\n        } else if (k.action == BACK)")
assert 'save(dst,bmp' in s and 'StretchDIBits(dc' in s and 'ps.rcPaint = client' in s
s=s[:s.index('int WINAPI wWinMain')] + r'''
void previews(int t);
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE prev,LPWSTR args,int show) {
    instance=inst;
    loadScript();
    registered=TRUE;
    shortcut=DEFAULT_KEY;
    options.zoom=4;
    for (theme=0;theme<6;theme++) {
        char file[100];
        for (int kind=0;kind<3;kind++) {
            face=kind==2?4:0;
            physicalHook=kind==0?(HHOOK)1:NULL;
            mapping.selected=kind==1?PHONETIC:STANDARD;
            options.hints=kind==1?1:2;
            ZeroMemory(routes,sizeof(routes));
            routes[33]=TRANSLATED;
            layout(704,250);
            arrangeHeader(NULL);
            sprintf(file,"out/%s-%d.bmp",kind==0?"bind":kind==1?"phonetic":"hand",theme);
            destination=file;
            paint(NULL);
        }
        previews(theme);
    }
    return 0;
}
'''
p.write_text(s,encoding="utf-8")
p=Path("popup.c")
s=p.read_text(encoding="utf-8").replace("CLEARTYPE_QUALITY","ANTIALIASED_QUALITY")
s=s.replace("static void paint(Card *c) {",common+"\nstatic void paint(Card *c) {")
s=s.replace("BeginPaint(c->h, &ps)","GetDC(NULL)").replace("GetClientRect(c->h, &r);\n    HBITMAP buffer", "r=(RECT){0,0,scale(c,c==&player?334:356),scale(c,card_height(c,FALSE))};\n    HBITMAP buffer")
s=s.replace("DeleteObject(buffer);\n    DeleteDC(dc);\n    EndPaint(c->h, &ps);","save(target,buffer,destination,r.right+1,r.bottom+1); DeleteObject(buffer); DeleteDC(dc); ReleaseDC(NULL,target);")
s=s.replace("BitBlt(target, 0, 0, r.right + 1, r.bottom + 1, dc, 0, 0, SRCCOPY);","GdiFlush();")
assert 'save(target,buffer' in s and 'r=(RECT)' in s
s+=r'''
void previews(int t) {
    char file[100];
    static Results data;
    const WCHAR *input[]={L"замок",L"друзьями",L"язык"};
    const char *slug[]={"zamok","friends","language"};
    for (int i=0;i<3;i++) {
        ZeroMemory(&data,sizeof(data));
        WCHAR path[MAX_PATH];
        GetFullPathNameW(L"..\\data\\RuKeyboard.dict",MAX_PATH,path,NULL);
        if(dictionary_lookup(path,input[i],&data) || !data.count) ExitProcess(5);
        Card card={0};
        card.dpi=288; card.data=&data; card.expanded=card.pin=(i==1);
        card.options=(Display){TRUE,TRUE,TRUE,FALSE,FALSE,TRUE,TRUE};
        lstrcpyW(card.text,input[i]);
        for(card.page=0;card.page<data.count;card.page++){
            measure_entry(&card);
            sprintf(file,"out/%s-%d-%d.bmp",slug[i],t,card.page);
            destination=file;
            paint(&card);
        }
    }
    player.dpi=288;
    player.state=PLAYER_SPEAKING; player.pass=1; player.total=3;
    lstrcpyW(player.text,L"друзьями");
    sprintf(file,"out/speak-%d.bmp",t);
    destination=file;
    paint(&player);
}
'''
p.write_text(s,encoding="utf-8")
