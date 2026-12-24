#include "rewind_assets.hpp"

#ifdef BNM_REWIND_EMBEDDED
#include "rewind_manifest.hpp"
#endif

bool rewind_enabled() noexcept {
#ifdef BNM_REWIND_EMBEDDED
    return true;
#else
    return false;
#endif
}

rewind_asset rewind_get_asset(std::string_view path) noexcept {
#ifdef BNM_REWIND_EMBEDDED
    for (const auto& asset : rewind_manifest) {
        if (path == asset.path) return {bnm_rewind_payload + asset.offset, asset.size, asset.type, asset.gzip};
    }
#else
    (void)path;
#endif
    return {};
}
