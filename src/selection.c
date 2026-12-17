#define COBJMACROS
#include "selection.h"
#include <initguid.h>
#include <uiautomation.h>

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
// Missing password metadata is not evidence that a control is safe.
static BOOL permitted(IUIAutomationElement *e) {
    VARIANT v;
    VariantInit(&v);
    BOOL ok = SUCCEEDED(IUIAutomationElement_GetCurrentPropertyValueEx(e, UIA_IsPasswordPropertyId,
                                                                       TRUE, &v)) &&
              V_VT(&v) == VT_BOOL && V_BOOL(&v) == VARIANT_FALSE;
    VariantClear(&v);
    return ok;
}
static BOOL same(IUIAutomation *a, IUIAutomationElement *e, const Selection *s) {
    IUIAutomationElement *now = NULL;
    BOOL equal = FALSE;
    if (SUCCEEDED(IUIAutomation_GetFocusedElement(a, &now)) && now) {
        if (FAILED(IUIAutomation_CompareElements(a, e, now, &equal)) || !permitted(now))
            equal = FALSE;
        IUIAutomationElement_Release(now);
    }
    return equal && selection_current(s);
}
LPCWSTR selection_read(Selection *s, int limit) {
    IUIAutomation *a = NULL;
    IUIAutomationElement *e = NULL;
    IUIAutomationTextPattern *p = NULL;
    IUIAutomationTextRangeArray *ranges = NULL;
    IUIAutomationTextRange *r = NULL;
    SAFEARRAY *boxes = NULL;
    BSTR text = NULL;
    int count = 0, pid = 0;
    DWORD owner = 0;
    LPCWSTR error = L"Selection unavailable or protected.";
    if (!selection_current(s) || limit < 1 || limit > TEXT_LIMIT)
        return error;
    GetWindowThreadProcessId(s->foreground, &owner);
    if (owner == GetCurrentProcessId() ||
        FAILED(CoCreateInstance(&CLSID_CUIAutomation, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IUIAutomation, (void **)&a)))
        return error;
    if (FAILED(IUIAutomation_GetFocusedElement(a, &e)) || !e || !permitted(e) ||
        FAILED(IUIAutomationElement_get_CurrentProcessId(e, &pid)) || pid <= 0 ||
        pid == (int)GetCurrentProcessId())
        goto done;
    if (FAILED(IUIAutomationElement_GetCurrentPatternAs(
            e, UIA_TextPatternId, &IID_IUIAutomationTextPattern, (void **)&p)) ||
        !p || FAILED(IUIAutomationTextPattern_GetSelection(p, &ranges)) || !ranges ||
        FAILED(IUIAutomationTextRangeArray_get_Length(ranges, &count)))
        goto done;
    if (count != 1) {
        error = L"Select one continuous range of text.";
        goto done;
    }
    if (FAILED(IUIAutomationTextRangeArray_GetElement(ranges, 0, &r)) || !r || !same(a, e, s) ||
        FAILED(IUIAutomationTextRange_GetText(r, limit + 1, &text)))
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
    if (ranges)
        IUIAutomationTextRangeArray_Release(ranges);
    if (p)
        IUIAutomationTextPattern_Release(p);
    if (e)
        IUIAutomationElement_Release(e);
    IUIAutomation_Release(a);
    return error;
}
