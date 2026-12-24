// Layout observation, foreground switching and optional display feedback.
// No hook, text translation, event injection or persisted input in this module.
enum { INPUT_TICK=72, SWITCH_CHECK=73 };
static HKL previousLayout, requestedLayout;
static HWND requestedFocus;
static BOOL watching, visibleInput, nativeAvailable;
static BOOL lit[64];

static HKL foregroundLayout(HWND fg) {
    DWORD tid=fg ? GetWindowThreadProcessId(fg,NULL) : 0;
    return tid ? GetKeyboardLayout(tid) : NULL;
}
static void rawWatch(BOOL enable) {
    if (enable==watching) return;
    RAWINPUTDEVICE keyboard={1,6,enable ? RIDEV_INPUTSINK : RIDEV_REMOVE,
                             enable ? mainWin : NULL};
    if (RegisterRawInputDevices(&keyboard,1,sizeof(keyboard))) watching=enable;
    if (!enable) {
        ZeroMemory(lit,sizeof(lit));
        ZeroMemory(highlightUntil,sizeof(highlightUntil));
        if (!physicalHook) hardwareCaps=hardwareShift=FALSE;
    }
}
static void observeInput(void) {
    HWND fg=GetForegroundWindow();
    HKL current=foregroundLayout(fg);
    int next=nativeAvailable ? profileIndex(current) : -1;
    BOOL changed=next!=observed;
    if (nativeEngine && current && next<0 && PRIMARYLANGID(LOWORD((ULONG_PTR)current))!=LANG_RUSSIAN &&
        fg!=mainWin && fg!=dialog && !menuActive)
        previousLayout=current;
    BOOL wasWatching=watching;
    if (changed) {
        rawWatch(FALSE);
        observed=next;
        bindTip();
    }
    rawWatch(visibleInput && nativeEngine && observed>=0 && !editor && !menuActive &&
             fg!=dialog && (highlight || options.sounds));
    if (watching && (!wasWatching || changed)) {
        hardwareCaps=(GetKeyState(VK_CAPITAL)&1)!=0;
        lit[42]=isHeld(VK_LSHIFT);
        lit[54]=isHeld(VK_RSHIFT);
        hardwareShift=lit[42] || lit[54];
    }
    if ((changed || watching!=wasWatching) && visibleInput) refreshLayout();
}
static void inputVisibility(BOOL visible) {
    visibleInput=visible;
    KillTimer(mainWin,INPUT_TICK);
    if (!visible) {
        rawWatch(FALSE);
        observed=-1;
        bindTip();
        return;
    }
    if (nativeAvailable) SetTimer(mainWin,INPUT_TICK,200,NULL);
    observeInput();
    refreshLayout();
}
static void configureEngine(BOOL changed) {
    if (changed || (physicalHook && !options.trayBind && !IsWindowVisible(mainWin))) {
        KillTimer(mainWin,SWITCH_CHECK);
        previousLayout=requestedLayout=NULL;
        requestedFocus=NULL;
        physicalWanted=FALSE;
        suspendPhysical();
        rawWatch(FALSE);
    }
    if (nativeEngine && physicalHook) suspendPhysical();
    if (!changed && physicalWanted && !physicalHook && !editor &&
        (options.trayBind || IsWindowVisible(mainWin))) setPhysical(TRUE);
    nativeAvailable=setupState()==READY;
    inputVisibility(IsWindowVisible(mainWin));
    bindTip();
}
static void rawFeedback(HRAWINPUT input) {
    if (!watching || !visibleInput || !nativeEngine || observed<0 || editor || menuActive ||
        (!highlight && !options.sounds)) return;
    HWND fg=GetForegroundWindow();
    if (!fg || fg==dialog || profileIndex(foregroundLayout(fg))!=observed) return;
    RAWINPUT raw;
    UINT size=sizeof(raw);
    if (GetRawInputData(input,RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER))==(UINT)-1 ||
        raw.header.dwType!=RIM_TYPEKEYBOARD) return;
    RAWKEYBOARD k=raw.data.keyboard;
    UINT scan=k.MakeCode;
    if (!scan || scan>=ARRAYSIZE(lit) || k.VKey==255 || (k.Flags&(RI_KEY_E0|RI_KEY_E1))) return;
    BOOL up=(k.Flags&RI_KEY_BREAK)!=0;
    BOOL held=lit[scan];
    lit[scan]=!up;
    hardwareShift=lit[42] || lit[54];
    if (scan==58 && !held && !up) hardwareCaps=!hardwareCaps;
    if (!up) accentFocus=NULL;
    int sound=up || bypassModifiers() ? 0 : scan==14 ? (held ? 3 : 2) : 1;
    PostMessageW(mainWin,PHYSICAL_FEEDBACK,up ? 0 : scan,sound);
}
static void verifySwitch(void) {
    KillTimer(mainWin,SWITCH_CHECK);
    HWND focus=requestedFocus;
    HKL expected=requestedLayout;
    requestedFocus=NULL;
    requestedLayout=NULL;
    observeInput();
    if (expected && focus==focusedControl() && foregroundLayout(focus)!=expected)
        warn(mainWin,L"The focused app did not switch. Use Win+Space or the Windows language selector.");
}
static void toggleInput(void) {
    if (installing || editor) return;
    HWND fg=GetForegroundWindow();
    HKL current=foregroundLayout(fg);
    if (!nativeEngine) {
        if (profileIndex(current)>=0) {
            warn(mainWin,L"Windows is already typing with RuBind. Switch away with Win+Space before using Portable.");
            return;
        }
        if (!IsWindowVisible(mainWin) && !options.trayBind) {
            physicalWanted=FALSE;
            toggle();
            setPhysical(TRUE);
        } else setPhysical(!physicalWanted);
        return;
    }
    if (requestedLayout) return;
    if (!nativeAvailable) {
        warn(mainWin,L"Open Settings → Keyboard to install or repair Native, or choose Portable input.");
        return;
    }
    HWND focus=focusedControl();
    if (!focus || !current || fg==mainWin || fg==dialog || foregroundLayout(focus)!=current) {
        warn(mainWin,L"Focus a text field in another app, then use Win+Space.");
        return;
    }
    HKL target=NULL;
    if (profileIndex(current)>=0) {
        if (!previousLayout || !loadedProfile(-1,previousLayout,&target)) {
            warn(mainWin,L"Choose your previous language with Win+Space.");
            return;
        }
    } else {
        if (!loadedProfile(nativePreset,NULL,&target)) {
            warn(mainWin,L"Open Settings → Keyboard, select your RuBind layout and click Load now. To keep it after sign-in, also add it in Windows language settings.");
            return;
        }
        if (PRIMARYLANGID(LOWORD((ULONG_PTR)current))!=LANG_RUSSIAN) previousLayout=current;
    }
    if (fg!=GetForegroundWindow() || focus!=focusedControl() ||
        !PostMessageW(focus,WM_INPUTLANGCHANGEREQUEST,0,(LPARAM)target)) {
        warn(mainWin,L"Windows could not deliver the request. Use Win+Space.");
        return;
    }
    requestedFocus=focus;
    requestedLayout=target;
    if (!SetTimer(mainWin,SWITCH_CHECK,600,NULL)) verifySwitch();
}

static void maintainInput(HWND h,BOOL remove) {
    if (installing) return;
    if (physicalHook) suspendPhysical();
    rawWatch(FALSE);
    manageLayouts(h,remove);
    // Installation is independent of the settings draft, including on Cancel.
    configureEngine(FALSE);
}
