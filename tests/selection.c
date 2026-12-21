// Exercise the real traversal using deterministic UIA provider doubles.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <windows.h>
static HWND foreground = (HWND)1;
static HWND under_pointer = (HWND)1;
#define GetForegroundWindow() foreground
#define GetGUIThreadInfo(thread, info) (((info)->hwndFocus = foreground), TRUE)
#define WindowFromPoint(point) under_pointer
#define GetAncestor(h, flag) (h)
#include "../src/selection.c"

typedef struct {
    IUIAutomationElement element;
    CONTROLTYPEID type;
    int password; // -1 simulates UIA's NotSupported sentinel
    BOOL text;
    int refs;
} Node;
static Node leaf, document, host;
static int queried, parents, length;
static IUIAutomationElement *emptyProvider;
static IUIAutomationTextRange range;
static IUIAutomationTextRangeArray ranges;
static IUIAutomationTextPattern pattern;
static IUIAutomationTreeWalker walker;

static ULONG WINAPI retain(IUIAutomationElement *e) { return ++((Node *)e)->refs; }
static ULONG WINAPI drop(IUIAutomationElement *e) { return --((Node *)e)->refs; }
static HRESULT WINAPI control(IUIAutomationElement *e, CONTROLTYPEID *t) {
    *t = ((Node *)e)->type;
    return S_OK;
}
static HRESULT WINAPI password(IUIAutomationElement *e, PROPERTYID id, BOOL ignore, VARIANT *v) {
    assert(id == UIA_IsPasswordPropertyId && ignore);
    int state = ((Node *)e)->password;
    if (state == -2)
        return E_FAIL;
    if (state < 0) {
        V_VT(v) = VT_I4;
        V_I4(v) = -1;
    } else {
        V_VT(v) = VT_BOOL;
        V_BOOL(v) = state ? VARIANT_TRUE : VARIANT_FALSE;
    }
    return S_OK;
}
static HRESULT WINAPI unavailable(IUIAutomation *a, VARIANT v, BOOL *value) {
    *value = V_VT(&v) == VT_I4 && V_I4(&v) == -1;
    return S_OK;
}
static HRESULT WINAPI get_pattern(IUIAutomationElement *e, PATTERNID id, REFIID iid, void **p) {
    assert(id == UIA_TextPatternId);
    queried++;
    length = emptyProvider ? e != emptyProvider : length;
    *p = ((Node *)e)->text ? &pattern : NULL;
    return S_OK;
}
static HRESULT WINAPI get_parent(IUIAutomationTreeWalker *w, IUIAutomationElement *e,
                                 IUIAutomationElement **p) {
    if (e == &host.element) { *p = NULL; return S_OK; }
    assert(e == &leaf.element || e == &document.element);
    parents++;
    *p = e == &leaf.element ? &document.element : &host.element;
    retain(*p);
    return S_OK;
}
static HRESULT WINAPI get_walker(IUIAutomation *a, IUIAutomationTreeWalker **w) {
    *w = &walker;
    return S_OK;
}
static HRESULT WINAPI get_selection(IUIAutomationTextPattern *p, IUIAutomationTextRangeArray **r) {
    *r = &ranges;
    return S_OK;
}
static HRESULT WINAPI get_length(IUIAutomationTextRangeArray *r, int *n) {
    *n = length;
    return S_OK;
}
static HRESULT WINAPI get_range(IUIAutomationTextRangeArray *r, int i,
                                IUIAutomationTextRange **out) {
    assert(i == 0 && length == 1);
    *out = &range;
    return S_OK;
}
static ULONG WINAPI release_walker(IUIAutomationTreeWalker *w) { return 0; }
static ULONG WINAPI release_pattern(IUIAutomationTextPattern *p) { return 0; }
static ULONG WINAPI release_array(IUIAutomationTextRangeArray *a) { return 0; }
static IUIAutomationElementVtbl elements = {.AddRef = retain,
                                            .Release = drop,
                                            .get_CurrentControlType = control,
                                            .GetCurrentPropertyValueEx = password,
                                            .GetCurrentPatternAs = get_pattern};
static HRESULT WINAPI compare(IUIAutomation *a, IUIAutomationElement *l, IUIAutomationElement *r,
                              BOOL *same) {
    *same = l == r;
    return S_OK;
}
static HRESULT WINAPI hit(IUIAutomation *a, POINT pt, IUIAutomationElement **e) {
    *e = &leaf.element;
    retain(*e);
    return S_OK;
}
static IUIAutomationVtbl automation = {.CompareElements = compare,
                                       .ElementFromPoint = hit,
                                       .CheckNotSupported = unavailable,
                                       .get_RawViewWalker = get_walker};
static void check(CONTROLTYPEID type, int privacy, BOOL direct, int parentPrivacy, int count,
                  LPCWSTR expected, int visits, int climbs) {
    leaf = (Node){{&elements}, type, privacy, direct};
    document = (Node){{&elements}, UIA_DocumentControlTypeId, parentPrivacy, TRUE};
    IUIAutomation client = {&automation};
    IUIAutomationTextRange *result = NULL;
    queried = parents = 0;
    length = count;
    LPCWSTR message = find_range(&client, &leaf.element, &result);
    assert(expected ? (message && !wcscmp(expected, message) && !result)
                    : (!message && result == &range));
    assert(queried == visits && parents == climbs);
    assert(leaf.refs == 0 && document.refs == 0);
}
static HRESULT WINAPI endpoints(IUIAutomationTextRange *r, enum TextPatternRangeEndpoint start,
                                IUIAutomationTextRange *other, enum TextPatternRangeEndpoint end,
                                int *distance) {
    *distance = -1;
    return S_OK;
}
int main(void) {
    IUIAutomationTextRangeVtbl methods = {.CompareEndpoints = endpoints};
    range.lpVtbl = &methods;
    IUIAutomationTreeWalkerVtbl w = {.GetParentElement = get_parent, .Release = release_walker};
    IUIAutomationTextPatternVtbl p = {.GetSelection = get_selection, .Release = release_pattern};
    IUIAutomationTextRangeArrayVtbl r = {
        .get_Length = get_length, .GetElement = get_range, .Release = release_array};
    walker.lpVtbl = &w;
    pattern.lpVtbl = &p;
    ranges.lpVtbl = &r;
    DWORD sequence = GetClipboardSequenceNumber();
    check(UIA_TextControlTypeId, -1, FALSE, -1, 1, NULL, 2, 1);
    check(UIA_HyperlinkControlTypeId, 0, FALSE, 0, 1, NULL, 2, 1);
    check(UIA_DocumentControlTypeId, -1, TRUE, 0, 1, NULL, 1, 0);
    check(UIA_DocumentControlTypeId, 0, FALSE, 0, 1, no_provider, 1, 0);
    check(UIA_EditControlTypeId, 0, TRUE, 0, 1, NULL, 1, 0);
    check(UIA_EditControlTypeId, 0, FALSE, 0, 1, no_provider, 1, 0);
    check(UIA_EditControlTypeId, -1, TRUE, 0, 1, protected_field, 0, 0);
    check(UIA_EditControlTypeId, 1, TRUE, 0, 1, protected_field, 0, 0);
    check(UIA_TextControlTypeId, 0, FALSE, 1, 1, protected_field, 1, 1);
    check(UIA_DocumentControlTypeId, -2, TRUE, 0, 1, protected_field, 0, 0);
    check(UIA_DocumentControlTypeId, 0, TRUE, 0, 0, no_range, 1, 0);
    check(UIA_DocumentControlTypeId, 0, TRUE, 0, 2, L"Select just one continuous range.", 1, 0);
    Selection s = {.foreground = foreground, .focus = foreground};
    IUIAutomation client = {&automation};
    IUIAutomationTextRange *result = NULL;
    host = (Node){{&elements}, UIA_PaneControlTypeId, 0, FALSE};
    leaf = (Node){{&elements}, UIA_TextControlTypeId, -1, FALSE};
    document = (Node){{&elements}, UIA_DocumentControlTypeId, -1, TRUE};
    length = 1;
    assert(!pane_range(&client, &host.element, &s, &result) && result == &range);
    result = NULL;
    // A provider exists but exposes no range. The page below it has one.
    host.text = TRUE;
    emptyProvider = &host.element;
    assert(!focused_range(&client, &host.element, &s, &result) && result == &range);
    result = NULL;
    // Firefox can also focus a document with the selection on its text child.
    leaf.text = TRUE;
    emptyProvider = &document.element;
    assert(!focused_range(&client, &document.element, &s, &result) && result == &range);
    result = NULL;
    leaf.password = 1;
    assert(focused_range(&client, &document.element, &s, &result) == protected_field);
    leaf.password = 0;
    under_pointer = (HWND)2;
    assert(focused_range(&client, &document.element, &s, &result) == no_range && !result);
    under_pointer = foreground;
    host.text = leaf.text = FALSE;
    emptyProvider = NULL;
    queried = 0;
    leaf.password = 1;
    assert(pane_range(&client, &host.element, &s, &result) == protected_field);
    leaf.password = 0;
    under_pointer = (HWND)2;
    assert(pane_range(&client, &host.element, &s, &result) == no_provider);
    under_pointer = foreground;
    document.type = UIA_GroupControlTypeId;
    assert(pane_range(&client, &host.element, &s, &result) == no_provider);
    assert(!queried && !result && !host.refs && !leaf.refs && !document.refs);
    assert(sequence == GetClipboardSequenceNumber());
    puts("Selection provider tests passed.");
    return 0;
}
