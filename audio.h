#pragma once
// Windows Core Audio. Keep endpoint interfaces local so unplugging a device
// never leaves a cached pointer to the old default.
static const GUID enumeratorId = {
    0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
static IMMDeviceEnumerator *enumerator() {
  IMMDeviceEnumerator *e = nullptr;
  CoCreateInstance(enumeratorId, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IMMDeviceEnumerator), (void **)&e);
  return e;
}
static bool volume(int &level, bool &mute, int set = -1, bool toggle = false) {
  IMMDeviceEnumerator *e = enumerator();
  if (!e)
    return false;
  IMMDevice *d = nullptr;
  e->GetDefaultAudioEndpoint(eRender, eConsole, &d);
  e->Release();
  if (!d)
    return false;
  IAudioEndpointVolume *v = nullptr;
  d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr, (void **)&v);
  d->Release();
  if (!v)
    return false;
  BOOL m = FALSE;
  float f = 0;
  v->GetMute(&m);
  if (toggle)
    v->SetMute(!m, nullptr);
  if (set >= 0) {
    v->SetMasterVolumeLevelScalar((set > 100 ? 100 : set) / 100.f, nullptr);
    if (set && m)
      v->SetMute(FALSE, nullptr);
  }
  bool ok = SUCCEEDED(v->GetMasterVolumeLevelScalar(&f)) && SUCCEEDED(v->GetMute(&m));
  v->Release();
  if (ok) {
    level = (int)(f * 100 + .5f);
    mute = m != FALSE;
  }
  return ok;
}
struct Outputs {
  LPWSTR id[32];
  wchar_t name[32][160];
  int n, active;
  void read() {
    active = -1;
    n = 0;
    auto e = enumerator();
    if (!e)
      return;
    IMMDevice *d = nullptr;
    LPWSTR current = nullptr;
    if (SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eConsole, &d))) {
      d->GetId(&current);
      d->Release();
    }
    IMMDeviceCollection *c = nullptr;
    if (SUCCEEDED(e->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &c))) {
      UINT total = 0;
      c->GetCount(&total);
      const PROPERTYKEY friendly = {
          {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
      for (UINT i = 0; i < total && n < 32; i++) {
        if (FAILED(c->Item(i, &d)))
          continue;
        if (SUCCEEDED(d->GetId(&id[n]))) {
          if (current && !lstrcmpW(current, id[n]))
            active = n;
          StringCchCopyW(name[n], 160, L"Ses cihazı");
          IPropertyStore *s = nullptr;
          if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &s))) {
            PROPVARIANT p = {};
            if (SUCCEEDED(s->GetValue(friendly, &p)) && p.vt == VT_LPWSTR)
              StringCchCopyW(name[n], 160, p.pwszVal);
            PropVariantClear(&p);
            s->Release();
          }
          n++;
        }
        d->Release();
      }
      c->Release();
    }
    CoTaskMemFree(current);
    e->Release();
  }
  void clear() {
    for (int i = 0; i < n; i++)
      CoTaskMemFree(id[i]);
    n = 0;
  }
};
// Same Windows PolicyConfig interface used by Nectar 1.11.0 (kua8, GPL-3.0).
static bool selectOutput(LPCWSTR id) {
  const GUID cls = {0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};
  const GUID iid = {0xf8679f50, 0x850a, 0x41cf, {0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8}};
  IUnknown *p = nullptr;
  if (FAILED(CoCreateInstance(cls, nullptr, CLSCTX_INPROC_SERVER, iid, (void **)&p)))
    return false;
  using Set = HRESULT(STDMETHODCALLTYPE *)(IUnknown *, LPCWSTR, ERole);
  auto fn = reinterpret_cast<Set>((*reinterpret_cast<void ***>(p))[13]);
  bool ok = true;
  for (int i = 0; i < 3; i++)
    if (FAILED(fn(p, id, (ERole)i)))
      ok = false;
  p->Release();
  return ok;
}
