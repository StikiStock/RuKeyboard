// The modal editor owns its draft. Its buttons never dispatch typing actions.
enum { SLOT = 400, HISTORY = 32 };
typedef struct {
    Arrangement history[HISTORY + 1];
    int current, last, selected, source, target;
    HFONT letterFont, hintFont;
    POINT origin;
    BOOL dragging;
} Draft;
static Draft draft;

static int slotRow(int n) { return n < 13 ? 0 : n < 24 ? 1 : 2; }
static LPCWSTR positionName(int pos, WCHAR name[2]) {
    int r = slotRow(pos);
    name[0] = hints[r][pos - rowStart[r]];
    name[1] = 0;
    switch (name[0]) {
    case L'`': return L"backtick";
    case L'[': return L"left bracket";
    case L']': return L"right bracket";
    case L';': return L"semicolon";
    case L'\'': return L"apostrophe";
    case L',': return L"comma";
    case L'.': return L"period";
    default: return name;
    }
}
static int slotIndex(HWND button) {
    int pos = GetDlgCtrlID(button) - SLOT;
    return (unsigned)pos < LETTER_COUNT && GetParent(button) == editor ? pos : -1;
}
static void displayDraft(void) {
    WCHAR message[120] = L"Click two letters to swap, or drag one onto another.";
    LPCWSTR letters = draft.history[draft.current].letters;
    for (int i = 0; i < LETTER_COUNT; i++) {
        WCHAR name[2];
        // The native button text doubles as its accessible name.
        WCHAR s[64];
        wsprintfW(s, L"%c, physical key %s%s", letters[i], positionName(i, name),
                  i == draft.selected ? L", selected" : L"");
        SetDlgItemTextW(editor, SLOT + i, s);
    }
    if (draft.selected >= 0) {
        int i = draft.selected;
        WCHAR name[2];
        wsprintfW(message, L"Selected %c on %s. Choose a second letter or press Esc to clear.",
                  letters[i], positionName(i, name));
    }
    SetDlgItemTextW(editor, 300, message);
    HWND focus = GetFocus();
    if ((!draft.current && focus == GetDlgItem(editor, 303)) ||
        (draft.current == draft.last && focus == GetDlgItem(editor, 304)))
        SetFocus(GetDlgItem(editor, SLOT));
    EnableWindow(GetDlgItem(editor, 303), draft.current > 0);
    EnableWindow(GetDlgItem(editor, 304), draft.current < draft.last);
    RedrawWindow(editor, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}
static void remember(Arrangement next) {
    draft.selected = -1;
    if (lstrcmpW(next.letters, draft.history[draft.current].letters)) {
        if (draft.current == HISTORY) {
            MoveMemory(draft.history, draft.history + 1, HISTORY * sizeof(Arrangement));
            draft.current--;
        }
        draft.last = ++draft.current;
        draft.history[draft.current] = next;
    }
    displayDraft();
}
static void selectSlot(int pos) {
    if (draft.selected < 0) {
        draft.selected = pos;
        displayDraft();
        return;
    }
    Arrangement next = draft.history[draft.current];
    WCHAR tmp = next.letters[pos];
    next.letters[pos] = next.letters[draft.selected];
    next.letters[draft.selected] = tmp;
    remember(next);
}
static int dropSlot(HWND button, LPARAM lp) {
    POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    ClientToScreen(button, &pt);
    if (abs(pt.x - draft.origin.x) >= GetSystemMetrics(SM_CXDRAG) ||
        abs(pt.y - draft.origin.y) >= GetSystemMetrics(SM_CYDRAG))
        draft.dragging = TRUE;
    return slotIndex(WindowFromPoint(pt));
}
static BOOL historyKey(WPARAM key) {
    return (key == 'Z' || key == 'Y') && (GetKeyState(VK_CONTROL) & 0x8000) &&
           !(GetKeyState(VK_MENU) & 0x8000);
}
static LRESULT CALLBACK slotProc(HWND button, UINT msg, WPARAM wp, LPARAM lp,
                                 UINT_PTR id, DWORD_PTR data) {
    int pos = (int)data;
    if ((msg == WM_GETDLGCODE || msg == WM_KEYDOWN) && historyKey(wp)) {
        if (msg == WM_GETDLGCODE)
            return DLGC_WANTMESSAGE;
        if (msg == WM_KEYDOWN) {
            if (GetCapture() == NULL) {
                BOOL redo = wp == 'Y' || (GetKeyState(VK_SHIFT) & 0x8000);
                SendMessageW(editor, WM_COMMAND, redo ? 304 : 303, 0);
            }
            return 0;
        }
    }
    if (pos < 0)
        return DefSubclassProc(button, msg, wp, lp);
    switch (msg) {
    case WM_SETFOCUS:
        if (draft.source < 0)
            SetDlgItemTextW(editor, 305, L"Arrow keys move. Space selects. Ctrl+Z undoes.");
        break;
    case WM_KILLFOCUS:
        SetDlgItemTextW(editor, 305, L"Save in Settings to keep your changes.");
        break;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_BUTTON |
               (wp == VK_RETURN || wp == VK_SPACE || wp == VK_ESCAPE ? DLGC_WANTMESSAGE : 0);
    case WM_KEYDOWN: {
        if (wp == VK_ESCAPE) {
            if (!(lp & (1L << 30))) {
                if (GetCapture() == button)
                    ReleaseCapture();
                else if (draft.selected >= 0) {
                    draft.selected = -1;
                    displayDraft();
                } else
                    EndDialog(editor, IDCANCEL);
            }
            return 0;
        }
        if (wp == VK_SPACE || wp == VK_RETURN) {
            if (!(lp & (1L << 30)))
                selectSlot(pos);
            return 0;
        }
        int r = slotRow(pos);
        int next = pos;
        if (wp == VK_LEFT || wp == VK_RIGHT)
            next = limit(pos + (wp == VK_LEFT ? -1 : 1), rowStart[r], rowStart[r + 1] - 1);
        else if (wp == VK_UP || wp == VK_DOWN) {
            int row = limit(r + (wp == VK_UP ? -1 : 1), 0, 2);
            next = limit(rowStart[row] + pos - rowStart[r] + r - row,
                         rowStart[row], rowStart[row + 1] - 1);
        } else
            break;
        SetFocus(GetDlgItem(editor, SLOT + next));
        return 0;
    }
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONDOWN:
        SetFocus(button);
        draft.source = pos;
        draft.dragging = FALSE;
        GetCursorPos(&draft.origin);
        SetCapture(button);
        InvalidateRect(button, NULL, FALSE);
        return 0;
    case WM_MOUSEMOVE:
        if (GetCapture() == button) {
            int target = dropSlot(button, lp);
            if (draft.dragging && target != draft.target) {
                draft.target = target;
                RedrawWindow(editor, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
            }
            if (draft.dragging)
                SetCursor(LoadCursorW(NULL, target < 0 ? IDC_NO : IDC_HAND));
            return 0;
        }
        break;
    case WM_LBUTTONUP:
        if (GetCapture() == button) {
            int target = dropSlot(button, lp);
            BOOL drag = draft.dragging;
            ReleaseCapture();
            if (drag && target >= 0 && target != pos) {
                draft.selected = pos;
                selectSlot(target);
            } else if (!drag && target == pos)
                selectSlot(pos);
        }
        return 0;
    case WM_CANCELMODE:
        if (GetCapture() == button)
            ReleaseCapture();
        break;
    case WM_CAPTURECHANGED:
        draft.source = draft.target = -1;
        draft.dragging = FALSE;
        RedrawWindow(editor, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
        break;
    }
    return DefSubclassProc(button, msg, wp, lp);
}
static void drawSlot(DRAWITEMSTRUCT *item) {
    int pos = item->CtlID - SLOT;
    BOOL active = pos == draft.selected || pos == draft.source || pos == draft.target;
    HDC dc = item->hDC;
    RECT rect = item->rcItem;
    int saved = SaveDC(dc);
    FillRect(dc, &rect, GetSysColorBrush(active ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    FrameRect(dc, &rect, GetSysColorBrush(active ? COLOR_HIGHLIGHTTEXT : COLOR_3DSHADOW));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(active ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    int r = slotRow(pos);
    LPCWSTR letter = draft.history[draft.current].letters + pos;
    RECT hint = rect;
    int inset = max(3, rect.right / 10);
    hint.left += inset + 1;
    hint.top += inset / 2;
    if (draft.hintFont)
        SelectObject(dc, draft.hintFont);
    DrawTextW(dc, hints[r] + pos - rowStart[r], 1, &hint, DT_SINGLELINE | DT_NOPREFIX);
    if (draft.letterFont)
        SelectObject(dc, draft.letterFont);
    rect.top += rect.bottom / 5;
    DrawTextW(dc, letter, 1, &rect, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    // A solid underline distinguishes selection from keyboard focus without color.
    if (pos == draft.selected || pos == draft.target) {
        RECT line = {inset, rect.bottom - inset - 1, rect.right - inset, rect.bottom - inset + 1};
        FillRect(dc, &line, GetSysColorBrush(COLOR_HIGHLIGHTTEXT));
    }
    if (item->itemState & ODS_FOCUS) {
        rect = item->rcItem;
        InflateRect(&rect, -2, -2);
        DrawFocusRect(dc, &rect);
    }
    RestoreDC(dc, saved);
}
static INT_PTR CALLBACK editProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INITDIALOG:
        editor = h;
        SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)smallIcon);
        RECT size = {0, 0, 0, 12};
        MapDialogRect(h, &size);
        draft.letterFont = CreateFontW(-size.bottom, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                        0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        draft.hintFont = CreateFontW(-max(9, size.bottom / 2), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                                     DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        const int commands[] = {301, 302, 303, 304, IDOK, IDCANCEL};
        for (int i = 0; i < ARRAYSIZE(commands); i++)
            SetWindowSubclass(GetDlgItem(h, commands[i]), slotProc, 1, (DWORD_PTR)-1);
        for (int i = 0; i < LETTER_COUNT; i++) {
            int r = slotRow(i);
            int x = 12 + (i - rowStart[r] + r) * 28, y = 27 + r * 27;
            RECT rect = {x, y, x + 26, y + 25};
            MapDialogRect(h, &rect);
            HWND key = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW |
                                     (i == 0 ? WS_TABSTOP | WS_GROUP : 0),
                                     rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                                     h, (HMENU)(INT_PTR)(SLOT + i), instance, NULL);
            if (!key || !SetWindowSubclass(key, slotProc, 1, i)) {
                EndDialog(h, -1);
                return TRUE;
            }
            SendMessageW(key, WM_SETFONT, SendMessageW(h, WM_GETFONT, 0, 0), FALSE);
        }
        displayDraft();
        SetForegroundWindow(h);
        SetFocus(GetDlgItem(h, SLOT));
        return FALSE;
    case WM_DRAWITEM:
        if (wp >= SLOT && wp < SLOT + LETTER_COUNT) {
            drawSlot((DRAWITEMSTRUCT *)lp);
            return TRUE;
        }
        break;
    case WM_COMMAND: {
        int cmd = LOWORD(wp);
        if (cmd >= SLOT && cmd < SLOT + LETTER_COUNT && HIWORD(wp) == BN_CLICKED)
            selectSlot(cmd - SLOT);
        else if (cmd == 301 || cmd == 302)
            remember(presets[cmd - 301]);
        else if (cmd == 303 || cmd == 304) {
            draft.selected = -1;
            draft.current = limit(draft.current + (cmd == 303 ? -1 : 1), 0, draft.last);
            displayDraft();
        } else if (cmd == IDCANCEL && !lp && draft.selected >= 0) {
            draft.selected = -1;
            displayDraft();
        } else if (cmd == IDOK || cmd == IDCANCEL)
            EndDialog(h, cmd);
        else
            return FALSE;
        return TRUE;
    }
    case WM_SHOWWINDOW:
        if (!wp && draft.source >= 0)
            ReleaseCapture();
        break;
    case WM_CLOSE:
        EndDialog(h, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}
static void editLayout(HWND h) {
    ZeroMemory(&draft, sizeof(draft));
    draft.source = draft.target = draft.selected = -1;
    draft.history[0] = mapping.hasCustom ? mapping.custom : *activeLayout();
    suspendPhysical();
    EnableWindow(mainWin, FALSE);
    INT_PTR result = DialogBoxW(instance, MAKEINTRESOURCEW(103), h, editProc);
    editor = NULL;
    if (draft.letterFont)
        DeleteObject(draft.letterFont);
    if (draft.hintFont)
        DeleteObject(draft.hintFont);
    if (!IsWindow(mainWin))
        return;
    EnableWindow(mainWin, TRUE);
    if (result == IDOK) {
        mapping.custom = draft.history[draft.current];
        mapping.hasCustom = TRUE;
        mapping.selected = CUSTOM;
    } else if (result == -1)
        warn(h, L"Could not open the layout editor.");
    syncLayout(h);
    if (physicalWanted && IsWindowVisible(mainWin))
        setPhysical(TRUE);
    else
        refreshLayout();
}
