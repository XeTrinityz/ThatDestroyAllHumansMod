#include "game/pictures.h"

#include <algorithm>
#include <deque>
#include <unordered_map>
#include <d3d11.h>

#include "game/game.h"
#include "game/layout.h"
#include "xt/core/log.h"
#include "xt/unreal/engine.h"

namespace tdah::pictures
{
    namespace
    {
        constexpr float Most = 256;
        // A long list asks for all of its pictures at once.
        constexpr size_t PerTick = 6;
        // How many ticks the graphics card gets to make a canvas.
        constexpr int Patience = 300;

        struct Vector2
        {
            float x;
            float y;
        };
        struct Colour
        {
            float red;
            float green;
            float blue;
            float alpha;
        };
        constexpr Colour White{1, 1, 1, 1};
        constexpr Colour Clear{0, 0, 0, 0};

        struct Picture
        {
            engine::Weak source;
            engine::Weak canvas;
            // Holds a reference of its own, so the picture outlives the canvas.
            void* view = nullptr;
            int ticks = 0;
        };

        // Game thread.
        std::unordered_map<uint64_t, Picture> pictures;
        std::deque<uint64_t> waiting;
        std::vector<uint64_t> drawn;

        ue::UObject* Draw(ue::UObject* resource)
        {
            const auto world = engine::World();
            const auto library = game::Defaults("KismetRenderingLibrary");
            const auto sprite = engine::FindClass("PaperSprite");
            const bool part = resource && sprite && engine::IsA(resource, sprite);
            // A sprite is a piece of a bigger texture.
            const auto texture = part ? game::Follow(resource, "PaperSprite", "SourceTexture") : resource;
            if (!texture || !world || !library)
                return nullptr;
            const auto whole = Vector2{static_cast<float>(game::Return<int32_t>(texture, "Blueprint_GetSizeX").value_or(0)),
                static_cast<float>(game::Return<int32_t>(texture, "Blueprint_GetSizeY").value_or(0))};
            const auto from = part ? game::Read<Vector2>(resource, "PaperSprite", "SourceUV").value_or(Vector2{}) : Vector2{};
            const auto size = part ? game::Read<Vector2>(resource, "PaperSprite", "SourceDimension").value_or(whole) : whole;
            if (whole.x <= 0 || whole.y <= 0 || size.x <= 0 || size.y <= 0)
                return nullptr;
            const float scale = std::min(1.0f, Most / std::max(size.x, size.y));
            const int width = std::max(1, static_cast<int>(size.x * scale)), height = std::max(1, static_cast<int>(size.y * scale));

            // ETextureRenderTargetFormat.
            constexpr uint8_t Rgba8 = 2;
            const auto canvas = game::Return<ue::UObject*>(library, "CreateRenderTarget2D", [&](game::Params& params) {
                return params.Set<ue::UObject*>("WorldContextObject", world) && params.Set("Width", width) && params.Set("Height", height) &&
                       params.Set("Format", Rgba8) && params.Set("ClearColor", Clear);
            }).value_or(nullptr);
            if (!canvas)
                return nullptr;
            ue::UObject* on = nullptr;
            // Engine.DrawToRenderTargetContext, which is only its target in a shipped game.
            ue::UObject* context = nullptr;
            game::Call(library, "BeginDrawCanvasToRenderTarget", [&](game::Params& params) {
                return params.Set<ue::UObject*>("WorldContextObject", world) && params.Set("TextureRenderTarget", canvas);
            }, [&](game::Params& params) {
                on = params.Get<ue::UObject*>("Canvas").value_or(nullptr);
                context = params.Get<ue::UObject*>("Context").value_or(nullptr);
            });
            if (!on)
                return nullptr;
            // EBlendMode. Copies the texture with its alpha, which blending on an empty canvas would lose.
            constexpr uint8_t Opaque = 0;
            game::Call(on, "K2_DrawTexture", [&](game::Params& params) {
                return params.Set("RenderTexture", texture) && params.Set("ScreenPosition", Vector2{}) &&
                       params.Set("ScreenSize", Vector2{static_cast<float>(width), static_cast<float>(height)}) &&
                       params.Set("CoordinatePosition", Vector2{from.x / whole.x, from.y / whole.y}) &&
                       params.Set("CoordinateSize", Vector2{size.x / whole.x, size.y / whole.y}) && params.Set("RenderColor", White) &&
                       params.Set("BlendMode", Opaque) && params.Set("PivotPoint", Vector2{0.5f, 0.5f});
            });
            game::Call(library, "EndDrawCanvasToRenderTarget",
                [&](game::Params& params) { return params.Set<ue::UObject*>("WorldContextObject", world) && params.Set("Context", context); });
            return canvas;
        }

        // Null until the render thread has made the canvas.
        void* ViewOf(const ue::UObject* texture)
        {
            const auto resource = ue::Read<const uint8_t*>(texture, xt::unreal::off::TextureResource);
            const auto made = resource ? ue::Read<const uint8_t*>(resource, xt::unreal::off::ResourceTexture) : nullptr;
            const auto view = made ? ue::Read<IUnknown*>(made, xt::unreal::off::D3D11TextureView) : nullptr;
            ID3D11ShaderResourceView* checked = nullptr;
            if (view)
                view->QueryInterface(IID_PPV_ARGS(&checked));
            return checked;
        }
    }

    void* Of(uint64_t key, ue::UObject* resource)
    {
        if (!resource)
            return nullptr;
        const auto [it, added] = pictures.try_emplace(key);
        if (added)
        {
            it->second.source = engine::MakeWeak(resource);
            waiting.push_back(key);
        }
        return it->second.view;
    }

    void Update()
    {
        std::erase_if(drawn, [](uint64_t key) {
            auto& picture = pictures[key];
            const auto canvas = picture.canvas.Get();
            picture.view = canvas ? ViewOf(canvas) : nullptr;
            if (picture.view)
                return true;
            if (canvas && ++picture.ticks < Patience)
                return false;
            log::Warn("a picture's canvas never got ready");
            return true;
        });
        for (size_t i = 0; i < PerTick && !waiting.empty(); ++i)
        {
            const auto key = waiting.front();
            waiting.pop_front();
            auto& picture = pictures[key];
            const auto canvas = Draw(picture.source.Get());
            if (!canvas)
                continue;
            picture.canvas = engine::MakeWeak(canvas);
            drawn.push_back(key);
        }
    }
}
