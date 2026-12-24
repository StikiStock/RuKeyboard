// Fixed tables only. Use Microsoft's type-4 constants for all non-text keys.
#include <windows.h>
#undef ALTNUMPAD_BIT
#include "kbd.h"
_Static_assert(sizeof(KBDTABLES) == 104, "AMD64 keyboard ABI");
static VK_TO_BIT bits[] = {
    { VK_SHIFT, KBDSHIFT }, { VK_CONTROL, KBDCTRL }, { VK_MENU, KBDALT }, {0}
};
static MODIFIERS modifiers = {bits, 3, {0, 1, 2, 3}};

#include "positions.inc"

#define KEY(sc) {0x##sc, X##sc | KBDEXT}
static VSC_VK extended[] = {
    KEY(10), KEY(19), KEY(1C), KEY(1D), KEY(20), KEY(21), KEY(22), KEY(24),
    KEY(2E), KEY(30), KEY(32), KEY(35), KEY(37), KEY(38), KEY(46), KEY(47),
    KEY(48), KEY(49), KEY(4B), KEY(4D), KEY(4F), KEY(50), KEY(51), KEY(52),
    KEY(53), KEY(5B), KEY(5C), KEY(5D), KEY(5F), KEY(65), KEY(66), KEY(67),
    KEY(68), KEY(69), KEY(6A), KEY(6B), KEY(6C), KEY(6D), {0}
};
static VSC_VK pauseKey[] = {{0x1D, Y1D}, {0}};
static VSC_LPWSTR names[] = {
    {1,L"Esc"}, {14,L"Backspace"}, {15,L"Tab"}, {28,L"Enter"}, {29,L"Ctrl"},
    {42,L"Shift"}, {54,L"Right Shift"}, {55,L"Num *"}, {56,L"Alt"}, {57,L"Space"},
    {58,L"Caps Lock"}, {69,L"Pause"}, {70,L"Scroll Lock"}, {71,L"Num 7"},
    {72,L"Num 8"}, {73,L"Num 9"}, {74,L"Num -"}, {75,L"Num 4"}, {76,L"Num 5"},
    {77,L"Num 6"}, {78,L"Num +"}, {79,L"Num 1"}, {80,L"Num 2"}, {81,L"Num 3"},
    {82,L"Num 0"}, {83,L"Num Del"}, {84,L"Sys Req"},
#include "function_names.inc"
    {0}
};
static VSC_LPWSTR extendedNames[] = {
    {28,L"Num Enter"}, {29,L"Right Ctrl"}, {53,L"Num /"}, {55,L"Print Screen"},
    {56,L"Right Alt"}, {69,L"Num Lock"}, {70,L"Break"}, {71,L"Home"}, {72,L"Up"},
    {73,L"Page Up"}, {75,L"Left"}, {77,L"Right"}, {79,L"End"}, {80,L"Down"},
    {81,L"Page Down"}, {82,L"Insert"}, {83,L"Delete"}, {91,L"Left Windows"},
    {92,L"Right Windows"}, {93,L"Application"}, {0}
};
// Keep the main digit row ahead of the keypad for VkKeyScanEx.
#define C(key, plain, upper, ctrl, both) {key,0,{plain,upper,ctrl,both}}
#define P(key, plain, upper) C(key,plain,upper,WCH_NONE,WCH_NONE)
static VK_TO_WCHARS4 characters[] = {
#include "letters.inc"
    P('1','1','!'), C('2','2','"',WCH_NONE,0), P('3','3',0x2116),
    P('4','4',';'), P('5','5','%'), C('6','6','?',WCH_NONE,30),
    P('7','7',':'), P('8','8','*'), P('9','9','('), P('0','0',')'),
    C(VK_OEM_MINUS,'-','_',WCH_NONE,31), P(VK_OEM_PLUS,'=','+'),
    P(VK_OEM_2,'.',','), C(VK_OEM_5,0x0301,'|',28,WCH_NONE),
    C(VK_OEM_102,'\\','|',28,WCH_NONE),
    C(VK_BACK,8,8,127,WCH_NONE), C(VK_ESCAPE,27,27,27,WCH_NONE),
    C(VK_RETURN,13,13,10,WCH_NONE), C(VK_SPACE,32,32,32,WCH_NONE),
    C(VK_CANCEL,3,3,3,WCH_NONE), P(VK_TAB,9,9), P(VK_DECIMAL,',',','),
    P(VK_ADD,'+','+'), P(VK_SUBTRACT,'-','-'), P(VK_MULTIPLY,'*','*'),
    P(VK_DIVIDE,'/','/'), {0}
};
static VK_TO_WCHARS1 keypad[] = {
    {VK_NUMPAD0,0,{'0'}}, {VK_NUMPAD1,0,{'1'}}, {VK_NUMPAD2,0,{'2'}},
    {VK_NUMPAD3,0,{'3'}}, {VK_NUMPAD4,0,{'4'}}, {VK_NUMPAD5,0,{'5'}},
    {VK_NUMPAD6,0,{'6'}}, {VK_NUMPAD7,0,{'7'}}, {VK_NUMPAD8,0,{'8'}},
    {VK_NUMPAD9,0,{'9'}}, {0}
};
static VK_TO_WCHAR_TABLE tables[] = {
    {(PVK_TO_WCHARS1)characters,4,sizeof(characters[0])},
    {keypad,1,sizeof(keypad[0])}, {0}
};
static KBDTABLES layout = {
    .pCharModifiers = &modifiers, .pVkToWcharTable = tables,
    .pKeyNames = names, .pKeyNamesExt = extendedNames,
    .pusVSCtoVK = positions, .bMaxVSCtoVK = ARRAYSIZE(positions),
    .pVSCtoVK_E0 = extended, .pVSCtoVK_E1 = pauseKey,
    .fLocaleFlags = MAKELONG(0, KBD_VERSION)
};
PKBDTABLES KbdLayerDescriptor(void) { return &layout; }
