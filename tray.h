// Ask Explorer to open its own overflow panel. If the shell has no accessible
// chevron, leave the real taskbar visible briefly for manual selection.
#include <uiautomation.h>
static bool openOverflow(HWND taskbar) {
  const GUID cls = {0xff48dba4, 0x60ef, 0x4201, {0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e}};
  IUIAutomation *u = nullptr;
  if (FAILED(CoCreateInstance(cls, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation), (void **)&u)))
    return false;
  IUIAutomationElement *root = nullptr;
  bool ok = false;
  if (SUCCEEDED(u->ElementFromHandle(taskbar, &root)) && root) {
    const wchar_t *ids[] = {L"NotificationChevron", L"OverflowButton", L"Gizli simgeleri göster",
                            L"Show hidden icons"};
    for (int i = 0; i < 4 && !ok; i++) {
      VARIANT v = {};
      v.vt = VT_BSTR;
      v.bstrVal = SysAllocString(ids[i]);
      IUIAutomationCondition *cond = nullptr;
      if (SUCCEEDED(u->CreatePropertyCondition(i < 2 ? UIA_AutomationIdPropertyId : UIA_NamePropertyId, v,
                                               &cond)) &&
          cond) {
        IUIAutomationElement *button = nullptr;
        if (SUCCEEDED(root->FindFirst(TreeScope_Descendants, cond, &button)) && button) {
          IUIAutomationInvokePattern *invoke = nullptr;
          if (SUCCEEDED(button->GetCurrentPatternAs(UIA_InvokePatternId, __uuidof(IUIAutomationInvokePattern),
                                                    (void **)&invoke)) &&
              invoke) {
            ok = SUCCEEDED(invoke->Invoke());
            invoke->Release();
          }
          button->Release();
        }
        cond->Release();
      }
      VariantClear(&v);
    }
    root->Release();
  }
  u->Release();
  return ok;
}
