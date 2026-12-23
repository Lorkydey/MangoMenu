#include <winrt/base.h>
#include "release_feed.h"
#include <cassert>
#include <cstdio>
#include <thread>

int main() {
    using releases::Status;
    constexpr auto preview = R"([{"tag_name":"v1.1.0-beta.26","draft":false,"prerelease":true}])";
    assert(releases::select(preview,"v1.1.0-beta.25").status==Status::Newer);
    assert(releases::select(preview,"v1.1.0-beta.26").status==Status::Current);
    for (auto url : {L"", L"https://example.com", L"https://discord.gg/another",
                     L"https://tipeee.com/mangomenu-extra", L"https://discord.gg/SY2AdKmb6F?x"})
        assert(!releases::openContact(url));
    puts("PASS unlisted credit destinations rejected");
    constexpr auto feed = R"([
        {"tag_name":"v1.1.0-beta.9","draft":false,"prerelease":true},
        {"tag_name":"v1.1.0-beta.11","draft":false,"prerelease":true},
        {"tag_name":"v1.1.0","draft":true,"prerelease":false},
        {"tag_name":"v1.0.2","draft":false,"prerelease":false,
         "body":"\"tag_name\":\"v8.8.8\"","assets":[{"tag_name":"v8.8.8","draft":false}]},
        {"tag_name":"v01.1.1","draft":false},{"tag_name":"v9.0.0-beta.0","draft":false},
        {"tag_name":"v42.0.0-extra","draft":false},{"tag_name":"v7.0.0"}
    ])";
    // Let each worker tear down its apartment before the next check starts.
    // Keeping WinRT initialized on the main thread would hide a stale factory.
    for (int i=0; i<6; ++i) {
        std::thread worker([&] {
            winrt::init_apartment();
            const auto result = releases::select(feed, i%2 ? "v1.1.0-beta.11" : "v1.1.0-beta.9");
            assert(result.status==(i%2 ? Status::Current : Status::Newer));
            assert(result.tag=="v1.1.0-beta.11");
            winrt::uninit_apartment();
        });
        worker.join();
    }
    puts("PASS six sequential release checks on independent WinRT workers");
    winrt::init_apartment();
    const auto beta = releases::select(feed,"v1.1.0-beta.9");
    assert(beta.status==Status::Newer && beta.tag=="v1.1.0-beta.11");
    assert(releases::pageUrl(beta.tag)==L"https://github.com/Lorkydey/MangoMenu/releases/tag/v1.1.0-beta.11");
    assert(releases::pageUrl("v1.1.0")==L"https://github.com/Lorkydey/MangoMenu/releases/tag/v1.1.0");
    for (auto tag : {"", "v1.2.3/../delete", "https://example.com", "v1.2.3?x", "v1.2.3#test", "v1.2.3 \"x\""})
        assert(releases::pageUrl(tag).empty());
    assert(releases::select(feed,"v1.1.0-beta.11").status==Status::Current);
    assert(releases::select(feed,"v1.1.0-beta.12").status==Status::Current);
    const auto stable = releases::select(feed,"v1.0.1");
    assert(stable.status==Status::Newer && stable.tag=="v1.0.2");
    assert(releases::select(feed,"v1.0.2").status==Status::Current);
    assert(releases::select(feed,"invalid").status==Status::Invalid);
    assert(releases::select(R"([{"tag_name":"v1.1.0","draft":false,"prerelease":false}])",
        "v1.1.0-rc.3").status==Status::Newer);
    assert(releases::select("[]","v1.0.0").status==Status::NoRelease);
    assert(releases::select("not JSON","v1.0.0").status==Status::Invalid);
    assert(releases::select(std::string(4194305,' '),"v1.0.0").status==Status::Invalid);
    winrt::uninit_apartment();
    puts("PASS release notifications, channels, version order, malformed metadata");
}
