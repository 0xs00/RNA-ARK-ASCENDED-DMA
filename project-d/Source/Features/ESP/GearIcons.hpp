#pragma once
#include <d3d11.h>
#include <wincodec.h>
#include <string>
#include <unordered_map>
#include <cctype>

#include <Overlay/Overlay.hpp>

namespace GearIcons
{
    enum Slot : uint8_t { Hat = 0, Shirt = 1, Pants = 2, Boots = 3, Gloves = 4, Shield = 8 };

    inline int SlotOrder(uint8_t slot)
    {
        switch (slot)
        {
        case Boots:  return 0;
        case Pants:  return 1;
        case Shirt:  return 2;
        case Gloves: return 3;
        case Hat:    return 4;
        case Shield: return 5;
        default:     return -1;
        }
    }

    inline const char* SlotSuffix(uint8_t slot)
    {
        switch (slot)
        {
        case Hat:    return "hat";
        case Shirt:  return "shirt";
        case Pants:  return "pants";
        case Boots:  return "boots";
        case Gloves: return "gloves";
        case Shield: return "shield";
        default:     return nullptr;
        }
    }

    inline const char* SlotLetter(uint8_t slot)
    {
        switch (slot)
        {
        case Hat:    return "H";
        case Shirt:  return "C";
        case Pants:  return "L";
        case Boots:  return "B";
        case Gloves: return "G";
        case Shield: return "S";
        default:     return "?";
        }
    }

    inline std::string IconName(const std::string& className, uint8_t slot)
    {
        const char* suffix = SlotSuffix(slot);
        if (!suffix) return {};
        std::string n = className;
        for (auto& ch : n) ch = (char)std::tolower((unsigned char)ch);
        auto has = [&](const char* s) { return n.find(s) != std::string::npos; };

        if (slot == Hat && has("gasmask"))     return "gasmask_hat";
        if (slot == Hat && has("nightvision")) return "nvg_hat";
        if (slot == Shield)
        {
            if (has("tek"))                  return "tek_shield";
            if (has("riot"))                 return "riot_shield";
            if (has("wood"))                 return "wood_shield";
            if (has("metal") || has("shield")) return "metal_shield";
            return {};
        }

        static constexpr std::pair<const char*, const char*> kMaterials[] = {
            { "desert",  "desert"  }, { "chitin", "chitin" }, { "ghillie", "ghillie" },
            { "cloth",   "cloth"   }, { "metal",  "flak"   }, { "flak",    "flak"    },
            { "riot",    "riot"    }, { "scuba",  "scuba"  }, { "tek",     "tek"     },
            { "fur",     "fur"     }, { "hide",   "hide"   },
        };
        for (const auto& [key, mat] : kMaterials)
            if (has(key))
            {
                if (std::string(mat) == "scuba" && slot == Gloves) return {};
                return std::string(mat) + "_" + suffix;
            }
        return {};
    }

    namespace detail
    {
        inline std::wstring IconDir()
        {
            wchar_t path[MAX_PATH]{};
            GetModuleFileNameW(nullptr, path, MAX_PATH);
            std::wstring dir(path);
            const size_t slash = dir.find_last_of(L"\\/");
            if (slash != std::wstring::npos) dir.resize(slash + 1);
            return dir + L"icons\\armor\\";
        }

        inline ID3D11ShaderResourceView* Load(const std::string& stem)
        {
            ID3D11Device* dev = Overlay::device;
            if (!dev || stem.empty()) return nullptr;

            static IWICImagingFactory* factory = [] {
                CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                IWICImagingFactory* f = nullptr;
                CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
                return f;
            }();
            if (!factory) return nullptr;

            const std::wstring file = IconDir() + std::wstring(stem.begin(), stem.end()) + L".png";
            IWICBitmapDecoder*     dec  = nullptr;
            IWICBitmapFrameDecode* frm  = nullptr;
            IWICFormatConverter*   conv = nullptr;
            ID3D11ShaderResourceView* srv = nullptr;
            UINT w = 0, h = 0;
            if (SUCCEEDED(factory->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
                SUCCEEDED(dec->GetFrame(0, &frm)) &&
                SUCCEEDED(factory->CreateFormatConverter(&conv)) &&
                SUCCEEDED(conv->Initialize(frm, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)) &&
                SUCCEEDED(conv->GetSize(&w, &h)) && w > 0 && h > 0 && w <= 1024 && h <= 1024)
            {
                std::vector<uint8_t> px((size_t)w * h * 4);
                if (SUCCEEDED(conv->CopyPixels(nullptr, w * 4, (UINT)px.size(), px.data())))
                {
                    D3D11_TEXTURE2D_DESC td{};
                    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
                    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                    td.SampleDesc.Count = 1;
                    td.Usage = D3D11_USAGE_DEFAULT;
                    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                    D3D11_SUBRESOURCE_DATA sd{ px.data(), w * 4, 0 };
                    ID3D11Texture2D* tex = nullptr;
                    if (SUCCEEDED(dev->CreateTexture2D(&td, &sd, &tex)))
                    {
                        D3D11_SHADER_RESOURCE_VIEW_DESC vd{};
                        vd.Format = td.Format;
                        vd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                        vd.Texture2D.MipLevels = 1;
                        dev->CreateShaderResourceView(tex, &vd, &srv);
                        tex->Release();
                    }
                }
            }
            if (conv) conv->Release();
            if (frm)  frm->Release();
            if (dec)  dec->Release();
            return srv;
        }
    }

    inline ImTextureID Texture(const std::string& stem)
    {
        static std::unordered_map<std::string, ID3D11ShaderResourceView*> cache;
        if (stem.empty()) return (ImTextureID)0;
        auto it = cache.find(stem);
        if (it == cache.end()) it = cache.emplace(stem, detail::Load(stem)).first;
        return (ImTextureID)(intptr_t)it->second;
    }
}
