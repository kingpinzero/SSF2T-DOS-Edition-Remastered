/*
 * Artwork / cornici: immagini PNG, JPG o BMP nella cartella "artwork" accanto a ssf2t.exe.
 * - immagine opaca: viene disegnata ai lati del gioco (sfondo);
 * - immagine con trasparenza (cornice stile MAME con la "finestra" dello schermo): viene disegnata
 *   sopra il gioco, che si vede attraverso la parte trasparente. Con "Dimensione gioco" si fa
 *   combaciare l'immagine con la finestra della cornice.
 * Decodifica con WIC (Windows Imaging Component, presente in Windows). Incluso da loader.c.
 */
#include <wincodec.h>

#define ART_MAX 32
static char g_art_files[ART_MAX][MAX_PATH];
static const char *g_art_opts[ART_MAX + 1];
static int g_art_n;                 /* numero di voci (0 = "Nessuno") */
static int g_art_sel;               /* voce scelta */
static char g_art_dir[MAX_PATH];

static void art_scan(void)
{
    GetModuleFileNameA(NULL, g_art_dir, MAX_PATH);
    char *sl = strrchr(g_art_dir, '\\'); if (sl) strcpy(sl + 1, "artwork"); else strcpy(g_art_dir, "artwork");
    CreateDirectoryA(g_art_dir, NULL);
    g_art_opts[0] = T(S_O_NONE); g_art_n = 1;
    const char *pats[] = { "*.png", "*.jpg", "*.jpeg", "*.bmp" };
    for (int k = 0; k < 4; k++) {
        char pat[MAX_PATH]; snprintf(pat, MAX_PATH, "%s\\%s", g_art_dir, pats[k]);
        WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if (g_art_n > ART_MAX) break;
            int dup = 0; for (int i = 1; i < g_art_n; i++) if (!_stricmp(g_art_files[i - 1], fd.cFileName)) dup = 1;
            if (dup) continue;
            strcpy(g_art_files[g_art_n - 1], fd.cFileName);
            g_art_opts[g_art_n] = g_art_files[g_art_n - 1];
            g_art_n++;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    lg("artwork: %d immagini in %s", g_art_n - 1, g_art_dir);
}

static void art_unload(void)
{
    if (g_s_art) { ID3D11ShaderResourceView_Release(g_s_art); g_s_art = NULL; }
    if (g_t_art) { ID3D11Texture2D_Release(g_t_art); g_t_art = NULL; }
    g_art_w = g_art_h = 0;
}

/* carica l'artwork scelto (g_art_sel) in una texture */
static void art_load(void)
{
    art_unload();
    if (!g_d3d_ok || g_art_sel <= 0 || g_art_sel >= g_art_n) return;
    char path[MAX_PATH]; snprintf(path, MAX_PATH, "%s\\%s", g_art_dir, g_art_files[g_art_sel - 1]);
    WCHAR wpath[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, MAX_PATH);
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IWICImagingFactory *fac = NULL; IWICBitmapDecoder *dec = NULL; IWICBitmapFrameDecode *fr = NULL; IWICFormatConverter *cv = NULL;
    uint8_t *px = NULL; UINT w = 0, h = 0;
    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&fac))) goto done;
    if (FAILED(IWICImagingFactory_CreateDecoderFromFilename(fac, wpath, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec))) goto done;
    if (FAILED(IWICBitmapDecoder_GetFrame(dec, 0, &fr))) goto done;
    if (FAILED(IWICImagingFactory_CreateFormatConverter(fac, &cv))) goto done;
    if (FAILED(IWICFormatConverter_Initialize(cv, (IWICBitmapSource *)fr, &GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))) goto done;
    IWICFormatConverter_GetSize(cv, &w, &h);
    if (!w || !h || w > 8192 || h > 8192) goto done;
    px = malloc((size_t)w * h * 4);
    if (!px || FAILED(IWICFormatConverter_CopyPixels(cv, NULL, w * 4, w * h * 4, px))) goto done;
    {
        int alpha = 0;
        for (size_t i = 0; i < (size_t)w * h; i++) if (px[i * 4 + 3] < 250) { alpha = 1; break; }
        D3D11_TEXTURE2D_DESC d = {0};
        d.Width = w; d.Height = h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd = { px, w * 4, 0 };
        if (SUCCEEDED(ID3D11Device_CreateTexture2D(g_dev, &d, &sd, &g_t_art)) &&
            SUCCEEDED(ID3D11Device_CreateShaderResourceView(g_dev, (ID3D11Resource *)g_t_art, NULL, &g_s_art))) {
            g_art_w = w; g_art_h = h; g_art_alpha = alpha;
            lg("artwork: %s (%ux%u, %s)", g_art_files[g_art_sel - 1], w, h, alpha ? "cornice trasparente: sopra il gioco" : "opaca: ai lati");
        }
    }
done:
    if (!g_s_art) lg("artwork: impossibile caricare %s", path);
    free(px);
    if (cv) IWICFormatConverter_Release(cv);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (dec) IWICBitmapDecoder_Release(dec);
    if (fac) IWICImagingFactory_Release(fac);
}

static void art_select_by_name(const char *name)
{
    g_art_sel = 0;
    for (int i = 1; i < g_art_n; i++) if (!_stricmp(g_art_files[i - 1], name)) g_art_sel = i;
}
