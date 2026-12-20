// Private to popup.c. All positions are in the original selection, except
// speechBase and positions, which translate SAPI's unaccented UTF-16 offsets.
static WCHAR replay[TEXT_LIMIT + 1];
static struct {
    BOOL full, deferred, manual, sizing, escape, looking, scrolling;
    int rate, width, height, rows, visible, top, size, lineHeight, customHeight;
    int hoverWord, pressedWord, lookupWord, wheel;
    DWORD hoverTime, leaveTime;
    HHOOK mouse;
    HFONT font;
    UINT positions[TEXT_LIMIT + 1], speechBase, spoken, offset, length;
    UINT starts[TEXT_LIMIT + 2], sentences, sentence;
    struct { UINT start, end; } row[TEXT_LIMIT + 1];
    int advance[TEXT_LIMIT + 1];
} reading;
static Card *definition;
static void leave_definition(void);

void popup_options(BOOL fullText, int rate) {
    reading.full = fullText;
    reading.rate = rate;
    reading.size = 18;
    reading.width = 380;
}
void popup_deferred(BOOL deferred) {
    if (reading.deferred != deferred) {
        reading.deferred = deferred;
        if (player.h)
            InvalidateRect(player.h, NULL, FALSE);
    }
}
static BOOL inside(HWND h, POINT point) {
    RECT box;
    return h && GetWindowRect(h, &box) && PtInRect(&box, point);
}
static BOOL outside_player(POINT point) {
    return !player.pin && !inside(player.h, point) &&
           !(definition && inside(definition->h, point));
}
static LRESULT CALLBACK outside_click(int code, WPARAM msg, LPARAM data) {
    if (code == HC_ACTION && (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
                              msg == WM_MBUTTONDOWN || msg == WM_XBUTTONDOWN) &&
        outside_player(((MSLLHOOKSTRUCT *)data)->pt))
        PostMessageW(player.h, WM_CLOSE, 0, 0);
    return CallNextHookEx(NULL, code, msg, data);
}
static int px_read(int value) {
    return MulDiv(value, player.dpi, 96);
}
static int row_for(UINT offset) {
    int lo = 0, hi = reading.rows;
    while (lo + 1 < hi) {
        int mid = (lo + hi) / 2;
        if (reading.row[mid].start <= offset) lo = mid;
        else hi = mid;
    }
    return lo;
}
static void follow_word(void) {
    if (reading.manual) return;
    int row = row_for(reading.offset);
    if (row < reading.top || row >= reading.top + reading.visible)
        reading.top = max(0, min(row - 1, reading.rows - reading.visible));
}
static void wrap_passage(int width, int available) {
    if (!reading.full) {
        reading.height = 130;
        return;
    }
    if (reading.font) DeleteObject(reading.font);
    reading.font = CreateFontW(-px_read(reading.size), 0, 0, 0, FW_NORMAL, 0, 0, 0,
        DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    HDC dc = GetDC(player.h);
    HGDIOBJ old = SelectObject(dc, reading.font);
    int end = lstrlenW(replay);
    reading.rows = 0;
    for (int i = 0; i < end;) {
        int n = 0, fit = 0;
        while (i+n < end && n < 512 && replay[i+n] != '\r' && replay[i+n] != '\n') ++n;
        SIZE extent;
        if (n)
            GetTextExtentExPointW(dc, replay+i, n, max(1, width - px_read(40)), &fit,
                                  reading.advance+i, &extent);
        if (n && !fit) fit = 1;
        if (fit < n) {
            int split = fit;
            while (split && !reading_space(replay[i+split-1])) --split;
            if (split) fit = split;
            else if (fit > 1 && IS_HIGH_SURROGATE(replay[i+fit-1])) --fit;
            while (i+fit < end && replay[i+fit] >= 0x300 && replay[i+fit] <= 0x36f)
                ++fit;
            GetTextExtentExPointW(dc, replay+i, fit, INT_MAX, NULL, reading.advance+i, &extent);
        }
        reading.row[reading.rows].start = i;
        reading.row[reading.rows++].end = i + fit;
        i += fit;
        if (replay[i] == '\r') ++i;
        if (replay[i] == '\n') ++i;
    }
    SelectObject(dc, old);
    ReleaseDC(player.h, dc);
    reading.lineHeight = reading.size + 9;
    int footer = reading.sentences > 1 || reading.rows > 1 ? 42 : 12;
    int fixed = 96 + footer;
    int height = reading.customHeight ? reading.customHeight : fixed + min(7, reading.rows) * reading.lineHeight;
    reading.height = min(available, max(fixed + reading.lineHeight, height));
    reading.visible = max(1, (reading.height - fixed) / reading.lineHeight);
    reading.top = min(reading.top, max(0, reading.rows - reading.visible));
    follow_word();
}
static int word_at(POINT p) {
    if (!reading.full || !reading.lineHeight || p.y < px_read(96) || p.x < px_read(14)) return -1;
    int row = reading.top + (MulDiv(p.y, 96, player.dpi) - 96) / reading.lineHeight;
    if (row >= reading.rows || row >= reading.top + reading.visible) return -1;
    UINT i = reading.row[row].start;
    while (i < reading.row[row].end && p.x >= px_read(14) + reading.advance[i]) ++i;
    if (i == reading.row[row].end || !word_part(replay, i)) return -1;
    while (i && word_part(replay, i-1)) --i;
    return (int)i;
}
static BOOL on_scrollbar(POINT p) {
    return reading.full && reading.rows > reading.visible && p.x >= px_read(reading.width-22) &&
           p.y >= px_read(96) && p.y < px_read(96 + reading.visible*reading.lineHeight);
}
static void scroll_to(POINT p) {
    int track = px_read(reading.visible*reading.lineHeight);
    int thumb = max(px_read(10), track * reading.visible / reading.rows);
    int row = MulDiv(p.y-px_read(96)-thumb/2, reading.rows-reading.visible, max(1,track-thumb));
    reading.top = max(0, min(reading.rows-reading.visible, row));
    reading.manual = TRUE;
    reading.hoverWord = -1;
    InvalidateRect(player.h, NULL, FALSE);
}
static void mark_position(UINT offset, UINT length) {
    reading.offset = offset;
    reading.length = length;
    while (reading.sentence && reading.starts[reading.sentence] > offset) --reading.sentence;
    while (reading.sentence+1 < reading.sentences && reading.starts[reading.sentence+1] <= offset)
        ++reading.sentence;
    follow_word();
    InvalidateRect(player.h, NULL, FALSE);
}
static void read_range(UINT start, UINT end) {
    if (end <= start) return;
    leave_definition();
    reading.manual = FALSE;
    reading.speechBase = 0;
    while (reading.speechBase < reading.spoken && reading.positions[reading.speechBase] < start)
        ++reading.speechBase;
    mark_position(start, 0);
    popup_deferred(FALSE);
    playback_seek(replay, start, end);
}
