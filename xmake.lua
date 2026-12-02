add_rules("mode.debug", "mode.release", "mode.releasedbg")

add_repositories("liteldev-repo https://github.com/LiteLDev/xmake-repo.git")
add_repositories("groupmountain-repo https://github.com/GroupMountain/xmake-repo.git")

if not has_config("vs_runtime") then
    set_runtimes("MD")
end

-- BDS 26.60 / LeviLamina 26.60.5：
-- GMLIB 26.60 的动态库不再导出 LangI18n / GMPlayer::setClientGamemode 等符号，
-- 动态链接会在加载期报 "The specified procedure could not be found"，
-- 因此改用 GMLIB 的静态 SDK（target_type=static），把实现链进本 DLL。
add_requires("levilamina 26.60.5", { configs = { target_type = "server" } })
add_requires("levibuildscript")
add_requires("gmlib 26.60.0")

target("FreeCamera")
    add_cxflags(
        "/EHa",
        "/utf-8",
        "/W4",
        "/w44265",
        "/w44289",
        "/w44296",
        "/w45263",
        "/w44738",
        "/w45204"
    )
    add_defines(
        "NOMINMAX", 
        "UNICODE", 
        "_HAS_CXX17",
        "_HAS_CXX20",
        "_HAS_CXX23"
    )
    add_files(
        "src/**.cpp",
        "src/**.rc"
    )
    add_includedirs("src")
    add_packages(
        "levilamina",
        "gmlib"
    )
    -- GMLIB 26.60 的 dll 不再导出 LangI18n / GMPlayer::setClientGamemode，
    -- 动态链接会在加载期报 "The specified procedure could not be found"。
    -- xmake-repo 的 gmlib 包同时装了 include-static/GMLIB-static.lib，
    -- 这里显式改用静态库，把实现链进 FreeCamera.dll。
    on_load(function (target)
        local pkg = target:pkg("gmlib")
        if pkg then
            target:add("includedirs", pkg:installdir("include-static"))
            target:add("linkdirs", pkg:installdir("lib"))
            target:add("links", "GMLIB-static")
        end
    end)
    -- 26.60 的 GMLIB.dll 不再导出 i18n / GMPlayer::setClientGamemode 等 mc 层符号，
    -- shared import lib 链接出来会在加载期报 "The specified procedure could not be found"。
    -- 改用 SDK-static 里的完整静态库，实现直接打进本插件。
    add_links("GMLIB-static")
    add_rules("@levibuildscript/linkrule")
    add_rules("@levibuildscript/modpacker")
    set_exceptions("none")
    set_kind("shared")
    set_languages("cxx20")
    set_symbols("debug")