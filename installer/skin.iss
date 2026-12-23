// The setup window: one page to choose and install, then progress, then done, drawn by us over Inno's own wizard. The
// wizard underneath still does the work (its buttons are pressed from here), and stays as it is for a quiet install, a
// high-contrast theme and /NOSKIN. Coordinates are 100 % pixels; pictures come from make-setup-art.ps1.
const
  SkW = 760; SkH = 480; SkX = 348; SkInner = 368;
  SkBack0 = $261008; // 8,16,38 as $BBGGRR
  SkCardC = $3A1A0E; SkWhite = $FFFFFF; SkText = $EDE2DC; SkMuted = $BFA594; SkLinkC = $FFB08C;
type
  TSkButton = record
    B: TBitmapButton; Kind, Text: String; X, Y, W, H, Frame, Frames, Goal: Integer; Base: TColor; Toggle, On: Boolean;
    Pic: array [0..6] of TBitmap;
  end;
var
  Skinned, SkReading, SkDoneShown: Boolean;
  SkScale, SkPage: Integer; // SkScale in percent; page 0 choose, 1 installing, 2 done, 3 a text
  SkPanel: TPanel; SkView: TBitmapImage; SkBackPic: TBitmap;
  SkB: array [0..10] of TSkButton; // 0 folder, 1..3 switches, 4 install, 5 license, 6 privacy, 7 start, 8 close, 9 back
  SkMemo: TRichEditViewer; SkTimer: Longword; SkFont, SkStatus: String; SkNow, SkGoal: Extended;

function SkSetTimer(hWnd, nIDEvent, uElapse, lpTimerFunc: Longword): Longword; external 'SetTimer@user32.dll stdcall';
function SkKillTimer(hWnd, nIDEvent: Longword): Bool; external 'KillTimer@user32.dll stdcall';
function SkCursor(var P: TPoint): Bool; external 'GetCursorPos@user32.dll stdcall';
function SkToClient(h: HWND; var P: TPoint): Bool; external 'ScreenToClient@user32.dll stdcall';
function SkKey(k: Integer): SmallInt; external 'GetAsyncKeyState@user32.dll stdcall';
function SkForeground: HWND; external 'GetForegroundWindow@user32.dll stdcall';
function SkAlpha(d: Longword; x, y, w, h: Integer; s: Longword; sx, sy, sw, sh: Integer; f: Longword): Bool; external 'AlphaBlend@msimg32.dll stdcall';
function SkCopy(d: Longword; x, y, w, h: Integer; s: Longword; sx, sy: Integer; op: Longword): Bool; external 'BitBlt@gdi32.dll stdcall';
function SkGetDC(h: HWND): Longword; external 'GetDC@user32.dll stdcall';
function SkFreeDC(h: HWND; dc: Longword): Integer; external 'ReleaseDC@user32.dll stdcall';
function SkValid(h: HWND; r: Longword): Bool; external 'ValidateRect@user32.dll stdcall';
function SkBkMode(dc: Longword; m: Integer): Integer; external 'SetBkMode@gdi32.dll stdcall';
function SkAddFont(f: String; flags, r: Longword): Integer; external 'AddFontResourceExW@gdi32.dll stdcall';
function SkClip(dc, rgn: Longword): Integer; external 'SelectClipRgn@gdi32.dll stdcall';
function SkRgn(x, y, x2, y2, w, h: Integer): Longword; external 'CreateRoundRectRgn@gdi32.dll stdcall';
function SkDelete(o: Longword): Bool; external 'DeleteObject@gdi32.dll stdcall';
function SkDwm(h: HWND; a: Longword; var v: Longword; n: Longword): Integer; external 'DwmSetWindowAttribute@dwmapi.dll stdcall delayload';

function P(v: Integer): Integer;
begin
  Result := (v * SkScale + 50) div 100;
end;
procedure SkBlit(C: TCanvas; X, Y: Integer; S: TBitmap);
begin
  SkAlpha(C.Handle, X, Y, S.Width, S.Height, S.Canvas.Handle, 0, 0, S.Width, S.Height, $01FF0000);
end;
procedure SkDraw(C: TCanvas; X, Y: Integer; const Name: String);
var g: TBitmap;
begin
  g := TBitmap.Create;
  try g.LoadFromFile(ExpandConstant('{tmp}\') + IntToStr(SkScale) + '-' + Name + '.bmp'); SkBlit(C, X, Y, g); finally g.Free; end;
end;
procedure SkFontSet(C: TCanvas; Size: Integer; Bold: Boolean; Color: TColor);
begin
  C.Font.Name := SkFont; C.Font.Height := -P(Size); C.Font.Color := Color;
  if Bold then C.Font.Style := [fsBold] else C.Font.Style := [];
  SkBkMode(C.Handle, 1);
end;
// Text in at most W pixels: smaller when it does not fit (long languages), never cut.
procedure SkLine(C: TCanvas; X, Y, W, Size: Integer; Bold: Boolean; Color: TColor; const T: String; Align: Integer);
var n: Integer;
begin
  n := Size; SkFontSet(C, n, Bold, Color);
  while (n > 9) and (C.TextWidth(T) > P(W)) do begin n := n - 1; SkFontSet(C, n, Bold, Color); end;
  n := P(Y) + (P(Size + 4) - C.TextHeight(T)) div 2;
  if Align = 1 then C.TextOut(P(X) + (P(W) - C.TextWidth(T)) div 2, n, T)
  else if Align = 2 then C.TextOut(P(X) + P(W) - C.TextWidth(T), n, T) else C.TextOut(P(X), n, T);
end;
// Several lines, broken at spaces (Japanese: anywhere).
procedure SkWrap(C: TCanvas; X, Y, W, Size, Step: Integer; Color: TColor; T: String);
var i, last, line: Integer;
begin
  SkFontSet(C, Size, False, Color); line := 0;
  while T <> '' do begin
    i := 1; last := 0;
    while (i <= Length(T)) and (C.TextWidth(Copy(T, 1, i)) <= P(W)) do begin if (T[i] = ' ') or (ActiveLanguage = 'ja') then last := i; i := i + 1; end;
    if i > Length(T) then last := Length(T) else if last = 0 then last := i - 1;
    C.TextOut(P(X), P(Y) + line * P(Step), Trim(Copy(T, 1, last))); T := Copy(T, last + 1, Length(T)); line := line + 1;
  end;
end;
function SkCanvas(W, H: Integer; Color: TColor): TBitmap;
begin
  Result := TBitmap.Create; Result.Width := W; Result.Height := H; Result.Canvas.Brush.Color := Color; Result.Canvas.Pen.Color := Color; Result.Canvas.Rectangle(0, 0, W, H);
end;
// Every look of a button is drawn once; the timer only swaps them.
procedure SkFrames(i: Integer);
var f, size: Integer; bold: Boolean; c: TColor;
begin
  for f := 0 to SkB[i].Frames - 1 do begin
    if SkB[i].Pic[f] <> nil then SkB[i].Pic[f].Free;
    SkB[i].Pic[f] := SkCanvas(P(SkB[i].W), P(SkB[i].H), SkB[i].Base);
    if SkB[i].Kind <> 'link' then SkDraw(SkB[i].Pic[f].Canvas, 0, 0, SkB[i].Kind + IntToStr(f));
    if SkB[i].Toggle then continue;
    size := 14; bold := False; c := SkText;
    if SkB[i].Kind = 'main' then begin size := 16; bold := True; c := SkWhite; end;
    if SkB[i].Kind = 'small' then size := 13;
    if SkB[i].Kind = 'link' then begin size := 13; if f = 0 then c := SkMuted else c := SkLinkC; end;
    SkLine(SkB[i].Pic[f].Canvas, 4, (SkB[i].H - size - 4) div 2, SkB[i].W - 8, size, bold, c, SkB[i].Text, 1);
  end;
end;
procedure SkPut(i: Integer);
begin
  SkB[i].B.Bitmap := SkB[i].Pic[SkB[i].Frame];
end;
procedure SkSay(i: Integer); // what a screen reader says
var s: String;
begin
  s := SkB[i].Text; if SkB[i].Toggle then if SkB[i].On then s := s + ' [x]' else s := s + ' [ ]';
  SkB[i].B.Caption := s;
end;
procedure SkAdd(i: Integer; const Kind, Text: String; X, Y, W, H, Frames: Integer; Base: TColor; Click: TNotifyEvent);
begin
  SkB[i].Kind := Kind; SkB[i].Text := Text; SkB[i].X := X; SkB[i].Y := Y; SkB[i].W := W; SkB[i].H := H; SkB[i].Frames := Frames; SkB[i].Base := Base;
  SkB[i].Toggle := Kind = 'switch';
  SkFrames(i);
  SkB[i].B := TBitmapButton.Create(WizardForm); SkB[i].B.Parent := SkPanel; SkB[i].B.BackColor := Base; SkB[i].B.Cursor := crHand;
  SkB[i].B.SetBounds(P(X) - 2, P(Y) - 2, P(W) + 4, P(H) + 4); // the button keeps 2 pixels around its picture for the focus frame
  SkB[i].B.OnClick := Click; SkB[i].B.Visible := False; SkPut(i); SkSay(i);
end;
// The page picture: everything that is not a button.
procedure SkPaint();
var C: TCanvas; w: Integer; s: String; dc: Longword;
begin
  C := SkView.Bitmap.Canvas; SkCopy(C.Handle, 0, 0, P(SkW), P(SkH), SkBackPic.Canvas.Handle, 0, 0, $00CC0020);
  if SkPage = 0 then begin
    SkLine(C, SkX, 40, SkInner, 27, True, SkWhite, CustomMessage('SkTitle'), 0);
    SkLine(C, SkX, 76, SkInner, 14, False, SkMuted, CustomMessage('SkSub'), 0);
    SkDraw(C, P(SkX), P(116), 'card-folder'); SkDraw(C, P(SkX), P(190), 'card-options');
    SkLine(C, SkX + 16, 126, 236, 12, False, SkMuted, CustomMessage('SkFolder'), 0);
    SkFontSet(C, 14, False, SkText); s := WizardForm.DirEdit.Text; w := Length(s);
    while (w > 8) and (C.TextWidth(s) > P(240)) do begin w := w - 1; s := Copy(WizardForm.DirEdit.Text, 1, 3) + '...' + Copy(WizardForm.DirEdit.Text, Length(WizardForm.DirEdit.Text) - w, w + 1); end;
    SkLine(C, SkX + 16, 147, 244, 14, False, SkText, s, 0);
    SkLine(C, SkX + 16, 206, 276, 14, False, SkText, CustomMessage('SkDesktop'), 0);
    SkLine(C, SkX + 16, 256, 276, 14, False, SkText, CustomMessage('StartWithWindows'), 0);
    SkLine(C, SkX + 16, 299, 276, 14, False, SkText, CustomMessage('SkStats'), 0);
    SkLine(C, SkX + 16, 319, 276, 12, False, SkMuted, CustomMessage('SkStatsSub'), 0);
  end else if SkPage = 1 then begin
    SkLine(C, SkX, 168, SkInner, 27, True, SkWhite, CustomMessage('SkInstalling'), 0);
    SkFontSet(C, 27, True, SkWhite); SkLine(C, SkX + 268, 168, 100, 27, True, SkLinkC, IntToStr(Round(SkNow * 100)) + '%', 2);
    SkDraw(C, P(SkX), P(222), 'track'); w := Round(P(SkInner) * SkNow);
    if w > P(8) then begin
      w := SkRgn(P(SkX), P(222), P(SkX) + w + 1, P(222) + P(8) + 1, P(8), P(8)); SkClip(C.Handle, w); SkDraw(C, P(SkX), P(222), 'fill'); SkClip(C.Handle, 0); SkDelete(w);
    end;
    SkLine(C, SkX, 244, SkInner, 13, False, SkMuted, SkStatus, 0);
  end else if SkPage = 2 then begin
    SkDraw(C, P(SkX - 10), P(86), 'done');
    SkLine(C, SkX, 164, SkInner, 27, True, SkWhite, CustomMessage('SkDone'), 0);
    SkWrap(C, SkX, 208, SkInner, 14, 22, SkMuted, CustomMessage('SkDoneText'));
  end;
  // Straight onto the window in one copy: a normal repaint erases first, which flickers while the bar runs.
  dc := SkGetDC(SkPanel.Handle); SkCopy(dc, 0, 0, P(SkW), P(SkH), C.Handle, 0, 0, $00CC0020); SkFreeDC(SkPanel.Handle, dc); SkValid(SkPanel.Handle, 0);
end;
procedure SkShow(Page: Integer);
var i: Integer; v: Boolean;
begin
  SkPage := Page; for i := 0 to 9 do SkB[i].B.Visible := False; SkMemo.Visible := False; SkPaint();
  for i := 0 to 9 do begin
    case i of 7, 8: v := Page = 2; 9: v := Page = 3; else v := Page = 0; end;
    SkB[i].B.Visible := v;
  end;
  SkMemo.Visible := Page = 3;
  if Page = 0 then WizardForm.ActiveControl := SkB[4].B else if Page = 2 then WizardForm.ActiveControl := SkB[7].B else if Page = 3 then WizardForm.ActiveControl := SkB[9].B;
end;
procedure SkTick(h, msg, id, time: Longword);
var c: TPoint; i, goal: Integer; over: Boolean; s: String;
begin
  if (SkPage = 1) then begin
    s := WizardForm.StatusLabel.Caption; if WizardForm.CurPageID <> wpInstalling then s := SkStatus;
    if (SkGoal > SkNow) or (s <> SkStatus) then begin
      SkStatus := s; SkNow := SkNow + (SkGoal - SkNow) * 0.14 + 0.002; if SkNow > SkGoal then SkNow := SkGoal; SkPaint();
    end else if (WizardForm.CurPageID = wpFinished) and (SkNow >= 1) and not SkDoneShown then begin SkDoneShown := True; SkShow(2); end;
    exit;
  end;
  if not SkCursor(c) then exit;
  SkToClient(SkPanel.Handle, c);
  for i := 0 to 9 do if SkB[i].B.Visible then begin
    over := (SkForeground() = WizardForm.Handle) and (c.X >= P(SkB[i].X)) and (c.X < P(SkB[i].X + SkB[i].W)) and (c.Y >= P(SkB[i].Y)) and (c.Y < P(SkB[i].Y + SkB[i].H));
    if SkB[i].Toggle then begin if SkB[i].On then goal := 6 else goal := 0; end
    else if SkB[i].Kind = 'link' then begin if over then goal := 1 else goal := 0; end
    else if over and (SkKey(1) < 0) then goal := 5 else if over then goal := 4 else goal := 0;
    if goal = SkB[i].Frame then continue;
    if goal > SkB[i].Frame then SkB[i].Frame := SkB[i].Frame + 1 else SkB[i].Frame := SkB[i].Frame - 1;
    SkPut(i);
  end;
end;
procedure SkSwitch(Sender: TObject);
var i: Integer;
begin
  for i := 1 to 3 do if SkB[i].B = Sender then begin SkB[i].On := not SkB[i].On; SkSay(i); end;
end;
// A folder the user can write to: BlueAsh installs without administrator rights and its updater replaces files there.
function SkWritable(const Dir: String): Boolean;
var made: Boolean; f: String;
begin
  made := not DirExists(Dir); if made and not ForceDirectories(Dir) then begin Result := False; exit; end;
  f := Dir + '\.blueash-setup'; Result := SaveStringToFile(f, 'x', False); if Result then DeleteFile(f);
  if made then RemoveDir(Dir);
end;
procedure SkFolderClick(Sender: TObject);
var d: String;
begin
  d := ExtractFileDir(WizardForm.DirEdit.Text);
  if not BrowseForFolder(SetupMessage(msgBrowseDialogLabel), d, True) then exit;
  if CompareText(ExtractFileName(RemoveBackslashUnlessRoot(d)), 'BlueAsh') <> 0 then d := AddBackslash(d) + 'BlueAsh';
  if SkWritable(d) then begin WizardForm.DirEdit.Text := d; SkShow(0); end else MsgBox(CustomMessage('SkNotWritable'), mbError, MB_OK);
end;
procedure SkInstallClick(Sender: TObject);
var t: String; i: Integer;
begin
  if SkPage <> 0 then exit;
  if not SkWritable(WizardForm.DirEdit.Text) then begin MsgBox(CustomMessage('SkNotWritable'), mbError, MB_OK); exit; end;
  t := '';
  for i := 1 to 3 do begin
    if i > 1 then t := t + ',';
    if not SkB[i].On then t := t + '!';
    case i of 1: t := t + 'desktopicon'; 2: t := t + 'autostart'; 3: t := t + 'usagestats'; end;
  end;
  WizardSelectTasks(t);
  SkNow := 0; SkGoal := 0; SkStatus := CustomMessage('SkClosing'); SkShow(1); SkPanel.Update;
  if not CloseBlueAsh() then begin SkShow(0); MsgBox(CustomMessage('CloseFailed'), mbError, MB_OK); exit; end;
  SkStatus := ''; WizardForm.NextButton.OnClick(WizardForm.NextButton);
end;
procedure SkTextClick(Sender: TObject);
begin
  if Sender = SkB[5].B then SkMemo.Text := WizardForm.LicenseMemo.Text else SkMemo.Text := WizardForm.InfoBeforeMemo.Text;
  SkShow(3);
end;
procedure SkBackClick(Sender: TObject);
begin
  SkShow(0);
end;
procedure SkFinishClick(Sender: TObject);
begin
  if WizardForm.RunList.Items.Count > 0 then WizardForm.RunList.Checked[WizardForm.RunList.Items.Count - 1] := Sender = SkB[7].B;
  WizardForm.NextButton.OnClick(WizardForm.NextButton);
end;
function SkArg(const Name: String): Boolean;
var i: Integer;
begin
  Result := False; for i := 1 to ParamCount do if CompareText(ParamStr(i), Name) = 0 then Result := True;
end;
procedure InitializeWizard();
var dpi: Integer; v: Longword; s: String;
begin
  if WizardSilent or HighContrastActive or SkArg('/NOSKIN') then exit;
  dpi := WizardForm.Font.PixelsPerInch;
  if dpi >= 192 then SkScale := 200 else if dpi >= 144 then SkScale := 150 else if dpi >= 120 then SkScale := 125 else SkScale := 100;
  if ExpandConstant('{param:SKSCALE}') <> '' then SkScale := StrToInt(ExpandConstant('{param:SKSCALE}'));
  ExtractTemporaryFiles('{tmp}\Pretendard-*.otf'); ExtractTemporaryFiles('{tmp}\' + IntToStr(SkScale) + '-*.bmp');
  SkFont := 'Pretendard';
  if (SkAddFont(ExpandConstant('{tmp}\Pretendard-Regular.otf'), $10, 0) = 0) or (SkAddFont(ExpandConstant('{tmp}\Pretendard-Bold.otf'), $10, 0) = 0) then SkFont := 'Segoe UI';
  if ActiveLanguage = 'ja' then SkFont := 'Yu Gothic UI';
  Skinned := True;
  WizardForm.Caption := CustomMessage('SkTitle'); WizardForm.ClientWidth := P(SkW); WizardForm.ClientHeight := P(SkH);
  v := 1; SkDwm(WizardForm.Handle, 20, v, 4); v := SkBack0; SkDwm(WizardForm.Handle, 35, v, 4); v := SkMuted; SkDwm(WizardForm.Handle, 36, v, 4);
  SkPanel := TPanel.Create(WizardForm); SkPanel.Parent := WizardForm; SkPanel.BevelOuter := bvNone; SkPanel.SetBounds(0, 0, P(SkW), P(SkH)); SkPanel.BringToFront;
  WizardForm.NextButton.TabStop := False; WizardForm.CancelButton.TabStop := False; WizardForm.BackButton.TabStop := False;
  SkBackPic := SkCanvas(P(SkW), P(SkH), SkBack0); SkDraw(SkBackPic.Canvas, 0, 0, 'back');
  SkLine(SkBackPic.Canvas, 24, 436, 260, 13, False, SkMuted, 'BlueAsh {#AppVersion}', 0);
  SkView := TBitmapImage.Create(WizardForm); SkView.Parent := SkPanel; SkView.SetBounds(0, 0, P(SkW), P(SkH)); SkView.Bitmap := SkBackPic;
  SkAdd(0, 'small', CustomMessage('SkChange'), SkX + 268, 131, 84, 32, 6, SkCardC, @SkFolderClick);
  SkAdd(1, 'switch', CustomMessage('SkDesktop'), SkX + 308, 203, 44, 24, 7, SkCardC, @SkSwitch);
  SkAdd(2, 'switch', CustomMessage('StartWithWindows'), SkX + 308, 253, 44, 24, 7, SkCardC, @SkSwitch);
  SkAdd(3, 'switch', CustomMessage('SkStats'), SkX + 308, 307, 44, 24, 7, SkCardC, @SkSwitch);
  SkAdd(4, 'main', CustomMessage('SkInstall'), SkX, 368, SkInner, 48, 6, SkBack0, @SkInstallClick);
  SkAdd(5, 'link', CustomMessage('SkLicense'), SkX, 428, 180, 26, 2, SkBack0, @SkTextClick);
  SkAdd(6, 'link', CustomMessage('SkPrivacy'), SkX + 188, 428, 180, 26, 2, SkBack0, @SkTextClick);
  SkAdd(7, 'main', CustomMessage('SkStart'), SkX, 312, SkInner, 48, 6, SkBack0, @SkFinishClick);
  SkAdd(8, 'side', CustomMessage('SkClose'), SkX, 372, SkInner, 44, 6, SkBack0, @SkFinishClick);
  SkAdd(9, 'side', CustomMessage('SkBack'), SkX, 408, SkInner, 44, 6, SkBack0, @SkBackClick);
  // The switch starts as the setting in BlueAsh is now, not as the last setup left it.
  SkB[3].On := not (RegQueryStringValue(HKCU, 'Software\ModeSwitch', 'UsageStats', s) and (s = '0'));
  SkMemo := TRichEditViewer.Create(WizardForm); SkMemo.UseRichEdit := False; SkMemo.Parent := SkPanel; SkMemo.SetBounds(P(SkX), P(32), P(SkInner), P(360)); SkMemo.ReadOnly := True; SkMemo.ScrollBars := ssVertical; SkMemo.BorderStyle := bsNone;
  SkMemo.StyleElements := [seBorder]; SkMemo.Color := SkBack0; SkMemo.Font.Name := SkFont; SkMemo.Font.Height := -P(13); SkMemo.Font.Color := SkText; SkMemo.Visible := False;
  SkShow(0);
  SkTimer := SkSetTimer(0, 0, 15, CreateCallback(@SkTick));
end;
procedure DeinitializeSetup();
begin
  if SkTimer <> 0 then SkKillTimer(0, SkTimer);
end;
// The task list is filled only when its page opens (what the last setup chose, else the defaults).
procedure SkTasks();
var i: Integer;
begin
  SkB[1].On := WizardIsTaskSelected('desktopicon'); SkB[2].On := WizardIsTaskSelected('autostart');
  for i := 1 to 3 do begin if SkB[i].On then SkB[i].Frame := 6; SkPut(i); SkSay(i); end;
end;
function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := Skinned and ((PageID = wpWelcome) or (PageID = wpLicense) or (PageID = wpInfoBefore) or (PageID = wpSelectDir) or (PageID = wpReady));
end;
// Enter presses the wizard's own Next button: it has to go through our page, or the switches would be ignored.
function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := not (Skinned and (CurPageID = wpSelectTasks) and (SkPage <> 1));
  if not Result then if SkPage = 3 then SkShow(0) else SkInstallClick(nil);
end;
procedure CancelButtonClick(CurPageID: Integer; var Cancel, Confirm: Boolean);
begin
  if Skinned and (SkPage in [0, 3]) then Confirm := False;
end;
procedure CurInstallProgressChanged(CurProgress, MaxProgress: Integer);
begin
  if Skinned and (MaxProgress > 0) then SkGoal := 0.98 * CurProgress / MaxProgress;
end;
