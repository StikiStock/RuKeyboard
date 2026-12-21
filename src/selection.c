#define COBJMACROS
#include "selection.h"
#include <initguid.h>
#include <uiautomation.h>
#ifdef TRACE_SELECTION
#include <stdio.h>
#endif

static BOOL mozilla(HWND window) {
    WCHAR cls[64] = {0};
    return GetClassNameW(window, cls, ARRAYSIZE(cls)) && !wcscmp(cls, L"MozillaWindowClass");
}

// Firefox can miss a selection made before accessibility starts. Connect
// to the foreground window without asking for any text or selection.
static HWINEVENTHOOK foregroundHook;
static LONG preparing;
static DWORD WINAPI prepare_browser(void *arg) {
    HWND window = arg;
    if (SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) {
        IUIAutomation *a = NULL;
        if (SUCCEEDED(CoCreateInstance(&CLSID_CUIAutomation, NULL, CLSCTX_INPROC_SERVER,
                                       &IID_IUIAutomation, (void **)&a))) {
            IUIAutomationElement *root = NULL;
            if (window == GetForegroundWindow() && mozilla(window) &&
                SUCCEEDED(IUIAutomation_ElementFromHandle(a, window, &root)) && root)
                IUIAutomationElement_Release(root);
            IUIAutomation_Release(a);
        }
        CoUninitialize();
    }
    InterlockedExchange(&preparing, 0);
    return 0;
}
static void CALLBACK on_foreground(HWINEVENTHOOK hook, DWORD event, HWND window, LONG object,
                                   LONG child, DWORD thread, DWORD time) {
    if (hook && hook == foregroundHook && mozilla(window) &&
        !InterlockedCompareExchange(&preparing, 1, 0) &&
        !QueueUserWorkItem(prepare_browser, window, WT_EXECUTEDEFAULT))
        InterlockedExchange(&preparing, 0);
}
void selection_watch(BOOL enabled) {
    if (!enabled && foregroundHook) {
        UnhookWinEvent(foregroundHook);
        foregroundHook = NULL;
    } else if (enabled && !foregroundHook) {
        foregroundHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL,
                                         on_foreground, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
        on_foreground(foregroundHook, EVENT_SYSTEM_FOREGROUND, GetForegroundWindow(), 0, 0, 0, 0);
    }
}

static HWND focused(void) {
    GUITHREADINFO info = {sizeof(info)};
    return GetGUIThreadInfo(0, &info) ? info.hwndFocus : NULL;
}
void selection_snapshot(Selection *s) {
    s->foreground = GetForegroundWindow();
    s->focus = focused();
    GetCursorPos(&s->cursor);
}
BOOL selection_current(const Selection *s) {
    return s->foreground && s->focus && s->foreground == GetForegroundWindow() &&
           s->focus == focused();
}
// A browser may omit IsPassword on structural nodes. Never accept an
// unknown password state on an edit control or an unclassified input.
static BOOL structural(CONTROLTYPEID t) {
    switch (t) {
    case UIA_DocumentControlTypeId:
    case UIA_TextControlTypeId:
    case UIA_HyperlinkControlTypeId:
    case UIA_GroupControlTypeId:
    case UIA_ListItemControlTypeId:
    case UIA_ListControlTypeId:
    case UIA_TableControlTypeId:
    case UIA_DataItemControlTypeId:
    case UIA_PaneControlTypeId:
    case UIA_WindowControlTypeId:
        return TRUE;
    default:
        return FALSE;
    }
}
static BOOL permitted(IUIAutomation *a, IUIAutomationElement *e, CONTROLTYPEID *type) {
    CONTROLTYPEID t = 0;
    if (FAILED(IUIAutomationElement_get_CurrentControlType(e, &t)))
        return FALSE;
    if (type)
        *type = t;
    VARIANT v;
    VariantInit(&v);
    BOOL ok = FALSE, unsupported = FALSE;
    if (SUCCEEDED(IUIAutomationElement_GetCurrentPropertyValueEx(e, UIA_IsPasswordPropertyId, TRUE,
                                                                 &v))) {
        if (V_VT(&v) == VT_BOOL)
            ok = V_BOOL(&v) == VARIANT_FALSE;
        else if (structural(t) && SUCCEEDED(IUIAutomation_CheckNotSupported(a, v, &unsupported)) &&
                 unsupported)
            ok = TRUE;
    }
    VariantClear(&v);
    return ok;
}
static LPCWSTR protected_field =
    L"Cannot verify field privacy. Select ordinary page text outside a form.";
static LPCWSTR no_provider =
    L"No text selection provider. Try selecting again, or use Enter Russian text… from the tray.";
static LPCWSTR no_range =
    L"No highlighted text exposed. Select one continuous passage and try again.";
static LPCWSTR changed = L"Focus changed. Select the text again.";

// A link or static text node can have focus while its document owns
// TextPattern. Search just that chain, never siblings, other tabs or windows.
static LPCWSTR find_range(IUIAutomation *a, IUIAutomationElement *focus,
                          IUIAutomationTextRange **result) {
    IUIAutomationTreeWalker *walker = NULL;
    IUIAutomationElement *node = focus;
    IUIAutomationElement_AddRef(node);
    LPCWSTR status = no_provider;
    for (int depth = 0; depth < 24 && node; depth++) {
        CONTROLTYPEID type;
        if (!permitted(a, node, &type)) {
            status = protected_field;
            break;
        }
#ifdef TRACE_SELECTION
        wprintf(L"Firefox control %d depth %d\n", type, depth);
#endif
        BOOL boundary = type == UIA_DocumentControlTypeId || type == UIA_WindowControlTypeId ||
                        !structural(type);
        IUIAutomationTextPattern *pattern = NULL;
        if (SUCCEEDED(IUIAutomationElement_GetCurrentPatternAs(
                node, UIA_TextPatternId, &IID_IUIAutomationTextPattern, (void **)&pattern)) &&
            pattern) {
            IUIAutomationTextRangeArray *ranges = NULL;
            int count = 0;
            HRESULT hr = IUIAutomationTextPattern_GetSelection(pattern, &ranges);
            IUIAutomationTextPattern_Release(pattern);
            if (SUCCEEDED(hr) && ranges) {
                hr = IUIAutomationTextRangeArray_get_Length(ranges, &count);
#ifdef TRACE_SELECTION
                wprintf(L"Firefox ranges %d\n", count);
#endif
                if (SUCCEEDED(hr) && count == 1)
                    hr = IUIAutomationTextRangeArray_GetElement(ranges, 0, result);
                IUIAutomationTextRangeArray_Release(ranges);
                if (SUCCEEDED(hr) && count > 1) {
                    status = L"Select just one continuous range.";
                    break;
                }
                if (SUCCEEDED(hr) && *result) {
                    // A collapsed caret on a leaf is not a document selection.
                    int distance = 0;
                    if (!structural(type) ||
                        FAILED(IUIAutomationTextRange_CompareEndpoints(
                            *result, TextPatternRangeEndpoint_Start, *result,
                            TextPatternRangeEndpoint_End, &distance)) ||
                        distance) {
                        status = NULL;
                        break;
                    }
                    IUIAutomationTextRange_Release(*result);
                    *result = NULL;
                }
                status = no_range;
            } else {
                if (ranges)
                    IUIAutomationTextRangeArray_Release(ranges);
                status = L"The application could not report its selection. Try again.";
            }
        }
        if (boundary)
            break;
        if (!walker && (FAILED(IUIAutomation_get_RawViewWalker(a, &walker)) || !walker))
            break;
        IUIAutomationElement *parent = NULL;
        if (FAILED(IUIAutomationTreeWalker_GetParentElement(walker, node, &parent)))
            break;
        IUIAutomationElement_Release(node);
        node = parent;
    }
    if (node)
        IUIAutomationElement_Release(node);
    if (walker)
        IUIAutomationTreeWalker_Release(walker);
    return status;
}
// A browser can expose selection on a document below a focused host, or
// on a text descendant of the focused document. Require the exact focus
// in the hit's ancestor chain, never just a matching browser process.
static LPCWSTR pane_range(IUIAutomation *a, IUIAutomationElement *focus, const Selection *s,
                          IUIAutomationTextRange **result) {
    CONTROLTYPEID type;
    if (!permitted(a, focus, &type))
        return protected_field;
    BOOL focusedDocument = type == UIA_DocumentControlTypeId;
    if ((!focusedDocument && type != UIA_PaneControlTypeId &&
         type != UIA_WindowControlTypeId && type != UIA_GroupControlTypeId) ||
        !selection_current(s) || GetAncestor(WindowFromPoint(s->cursor), GA_ROOT) != s->foreground)
        return no_provider;
    IUIAutomationTreeWalker *walker = NULL;
    IUIAutomationElement *hit = NULL, *node = NULL;
    LPCWSTR status = no_provider;
    if (FAILED(IUIAutomation_ElementFromPoint(a, s->cursor, &hit)) || !hit ||
        FAILED(IUIAutomation_get_RawViewWalker(a, &walker)) || !walker)
        goto done;
    node = hit;
    IUIAutomationElement_AddRef(node);
    BOOL document = FALSE;
    for (int depth = 0; depth < 32 && node; depth++) {
        BOOL equal = FALSE;
        if (FAILED(IUIAutomation_CompareElements(a, node, focus, &equal)))
            break;
        if (equal) {
            if ((document || (focusedDocument && depth > 0)) && selection_current(s))
                status = find_range(a, hit, result);
            break;
        }
        if (!permitted(a, node, &type) || !structural(type)) {
            status = protected_field;
            break;
        }
        if (type == UIA_WindowControlTypeId)
            break;
        if (type == UIA_DocumentControlTypeId) {
            if (focusedDocument) break; // Do not cross into a different document.
            document = TRUE;
        }
        IUIAutomationElement *parent = NULL;
        if (FAILED(IUIAutomationTreeWalker_GetParentElement(walker, node, &parent)))
            break;
        IUIAutomationElement_Release(node);
        node = parent;
    }
done:
    if (node)
        IUIAutomationElement_Release(node);
    if (hit)
        IUIAutomationElement_Release(hit);
    if (walker)
        IUIAutomationTreeWalker_Release(walker);
    return status;
}
static LPCWSTR focused_range(IUIAutomation *a, IUIAutomationElement *focus,
                             const Selection *s, IUIAutomationTextRange **result) {
    LPCWSTR status = find_range(a, focus, result);
    if (status != no_provider && status != no_range)
        return status;
    LPCWSTR hit = pane_range(a, focus, s, result);
    return hit == no_provider ? status : hit;
}
static BOOL same(IUIAutomation *a, IUIAutomationElement *e, const Selection *s) {
    IUIAutomationElement *now = NULL;
    BOOL equal = FALSE;
    if (SUCCEEDED(IUIAutomation_GetFocusedElement(a, &now)) && now) {
        if (FAILED(IUIAutomation_CompareElements(a, e, now, &equal)) || !permitted(a, now, NULL))
            equal = FALSE;
        IUIAutomationElement_Release(now);
    }
    return equal && selection_current(s);
}
static LPCWSTR read_focused(IUIAutomation *a, Selection *s, int limit) {
    IUIAutomationElement *e = NULL, *enclosing = NULL;
    IUIAutomationTextRange *r = NULL;
    SAFEARRAY *boxes = NULL;
    BSTR text = NULL;
    int pid = 0;
    LPCWSTR error = L"Windows could not identify the focused control.";
    if (FAILED(IUIAutomation_GetFocusedElement(a, &e)) || !e ||
        FAILED(IUIAutomationElement_get_CurrentProcessId(e, &pid)) || pid <= 0 ||
        pid == (int)GetCurrentProcessId())
        goto done;
    error = focused_range(a, e, s, &r);
    if (error)
        goto done;
    error = protected_field;
    if (FAILED(IUIAutomationTextRange_GetEnclosingElement(r, &enclosing)) || !enclosing ||
        !permitted(a, enclosing, NULL))
        goto done;
    error = changed;
    if (!same(a, e, s))
        goto done;
    error = L"Windows could not read this selection.";
    if (FAILED(IUIAutomationTextRange_GetText(r, limit + 1, &text)))
        goto done;
    if (!SysStringLen(text)) {
        error = L"Select some Russian text first.";
        goto done;
    }
    if (SysStringLen(text) > (UINT)limit || SysStringLen(text) != wcslen(text)) {
        error = L"Select a shorter passage.";
        goto done;
    }
    if (limit < TEXT_LIMIT && SUCCEEDED(IUIAutomationTextRange_GetBoundingRectangles(r, &boxes)) &&
        boxes && SafeArrayGetDim(boxes) == 1 && SafeArrayGetElemsize(boxes) == sizeof(double) &&
        boxes->rgsabound[0].cElements >= 4) {
        double *b;
        if (SUCCEEDED(SafeArrayAccessData(boxes, (void **)&b))) {
            if (b[0] > -100000 && b[0] < 100000 && b[1] > -100000 && b[1] < 100000 && b[2] > 0 &&
                b[2] < 100000 && b[3] > 0 && b[3] < 10000)
                s->bounds =
                    (RECT){(LONG)b[0], (LONG)b[1], (LONG)(b[0] + b[2]), (LONG)(b[1] + b[3])};
            SafeArrayUnaccessData(boxes);
        }
    }
    error = changed;
    if (same(a, e, s)) {
        wcscpy(s->text, text);
        error = NULL;
    }
done:
    if (text) {
        SecureZeroMemory(text, SysStringByteLen(text));
        SysFreeString(text);
    }
    if (boxes)
        SafeArrayDestroy(boxes);
    if (r)
        IUIAutomationTextRange_Release(r);
    if (enclosing)
        IUIAutomationElement_Release(enclosing);
    if (e)
        IUIAutomationElement_Release(e);
    return error;
}

LPCWSTR selection_read(Selection *s, int limit) {
    if (!selection_current(s) || limit < 1 || limit > TEXT_LIMIT)
        return changed;
    DWORD owner = 0;
    GetWindowThreadProcessId(s->foreground, &owner);
    if (!owner || owner == GetCurrentProcessId())
        return L"Select text in another application.";
    IUIAutomation *a = NULL;
    if (FAILED(CoCreateInstance(&CLSID_CUIAutomation, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IUIAutomation, (void **)&a)))
        return L"Windows UI Automation is unavailable.";
    LPCWSTR error = read_focused(a, s, limit);
    // Give Firefox an extra opportunity to initialize its accessibility tree
    // on a cold first request. Successful lookups never sleep.
    int retries = mozilla(s->foreground) ? 2 : 1;
    for (int i = 0; i < retries && selection_needs_paste(error); ++i) {
        Sleep(i ? 250 : 120);
        if (!selection_current(s)) {
            error = changed;
            break;
        }
        error = read_focused(a, s, limit);
    }
    IUIAutomation_Release(a);
    return error;
}

BOOL selection_needs_paste(LPCWSTR error) {
    return error == no_provider || error == no_range;
}
