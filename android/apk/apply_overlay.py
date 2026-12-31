"""Apply Cangjie+ standalone APK overlay onto a checked-out fcitx5-android-fx tree."""

import argparse
from pathlib import Path
import re
import shutil
import zipfile


REPO = Path(__file__).resolve().parent.parent.parent
APK_DIR = Path(__file__).resolve().parent

APP_ID = "io.github.rubbersoul1126.cangjieplus"
VERSION_NAME = "1.1"
BASE_VERSION_CODE = 1011  # arm64-v8a => 10112 (upgrades cleanly over 1.1-beta 10102)

DEFAULT_RIME_USER_YAML = """var:
  option:
    prediction: true
"""


def replace_exact(path: Path, old: str, new: str, label: str) -> None:
    text = path.read_text(encoding="utf-8")
    if old not in text:
        raise RuntimeError(f"[{label}] Target snippet not found in {path}")
    count = text.count(old)
    if count != 1:
        raise RuntimeError(f"[{label}] Expected 1 match in {path}, found {count}")
    path.write_text(text.replace(old, new, 1), encoding="utf-8", newline="\n")


def build_seed_zip(dest_zip: Path) -> None:
    dest_zip.parent.mkdir(parents=True, exist_ok=True)
    added: dict[str, Path] = {}

    def collect(src_dir: Path, zip_prefix: str) -> None:
        if not src_dir.is_dir():
            raise FileNotFoundError(src_dir)
        for p in sorted(src_dir.rglob("*")):
            if p.is_file():
                rel = f"{zip_prefix}/{p.relative_to(src_dir).as_posix()}"
                if rel in added:
                    raise RuntimeError(f"Duplicate seed zip entry: {rel}")
                added[rel] = p

    collect(REPO / "shared", "data/rime")
    collect(REPO / "android/rime", "data/rime")
    collect(REPO / "android/fcitx", "")

    with zipfile.ZipFile(dest_zip, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for rel, src in sorted(added.items()):
            arcname = rel.lstrip("/")
            zf.write(src, arcname)
        if "data/rime/user.yaml" not in {k.lstrip("/") for k in added}:
            zf.writestr("data/rime/user.yaml", DEFAULT_RIME_USER_YAML.encode("utf-8"))

    # Sanity-check essential seed entries
    with zipfile.ZipFile(dest_zip) as zf:
        names = set(zf.namelist())
        required = {
            "config/profile",
            "config/TextKeyboardLayout.json",
            "data/inputmethod/rime.conf",
            "data/rime/cangjie.schema.yaml",
            "data/rime/cangjie.dict.yaml",
            "data/rime/predict.db",
            "data/rime/user.yaml",
            "data/rime/lua/cj_input_roots.lua",
            "data/rime/lua/cj_android_zhuyin.lua",
            "fonts/fontset.json",
        }
        missing = sorted(required - names)
        if missing:
            raise RuntimeError(f"Seed zip missing required files: {missing}")
    print(f"[seed] Created {dest_zip} ({dest_zip.stat().st_size:,} bytes, {len(names)} files)")


def copy_icons(upstream: Path) -> None:
    res_src = APK_DIR / "res"
    if not res_src.is_dir():
        raise FileNotFoundError(f"Icon resources not found at {res_src}")

    # Adaptive icon background XML goes to app/src/main/res/drawable/
    bg_xml = res_src / "drawable/ic_launcher_background.xml"
    shutil.copy2(bg_xml, upstream / "app/src/main/res/drawable/ic_launcher_background.xml")

    # Launcher mipmap & adaptive foreground PNGs go to BOTH app/src/fx/res and app/src/main/res
    for target_res in (upstream / "app/src/fx/res", upstream / "app/src/main/res"):
        for p in sorted(res_src.rglob("*.png")):
            rel = p.relative_to(res_src)
            dst = target_res / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(p, dst)
    print("[icons] Installed Cangjie+ blue '倉' launcher icons")


def patch_versions(upstream: Path) -> None:
    p = upstream / "build-logic/convention/src/main/kotlin/Versions.kt"
    text = p.read_text(encoding="utf-8")
    text, n1 = re.subn(
        r"const val baseVersionCode = \d+",
        f"const val baseVersionCode = {BASE_VERSION_CODE}",
        text,
        count=1,
    )
    text, n2 = re.subn(
        r'const val baseVersionName = "[^"]+"',
        f'const val baseVersionName = "{VERSION_NAME}"',
        text,
        count=1,
    )
    if n1 != 1 or n2 != 1:
        raise RuntimeError(f"Failed to patch Versions.kt (n1={n1}, n2={n2})")
    p.write_text(text, encoding="utf-8", newline="\n")
    print(f"[versions] Patched Versions.kt (baseVersionCode={BASE_VERSION_CODE}, baseVersionName={VERSION_NAME})")


def patch_app_gradle(upstream: Path) -> None:
    p = upstream / "app/build.gradle.kts"
    replace_exact(
        p,
        'val appIdBase = packageBase\nval appIdFxSuffix = ".fx"',
        f'val appIdBase = "{APP_ID}"\nval appIdFxSuffix = ""',
        "appIdBase",
    )
    replace_exact(
        p,
        '                    "androidnotification"\n                )',
        '                    "androidnotification",\n                    // embedded Rime engine for standalone Cangjie+ APK\n                    "rime"\n                )',
        "cmake targets",
    )
    replace_exact(
        p,
        '        // same for the pinyinhelper stroke/table data and the opencc dictionary\n'
        '        "usr/share/fcitx5/pinyinhelper",\n'
        '        "usr/share/opencc"\n    )',
        '        // keep usr/share/opencc bundled for embedded Rime simplifier\n'
        '        "usr/share/fcitx5/pinyinhelper"\n    )',
        "keep opencc",
    )
    replace_exact(
        p,
        "    installPrebuiltAssets = true\n}",
        '    installPrebuiltAssets = true\n}\n\ngenerateDataDescriptor {\n'
        '    symlinks.put("usr/share/rime-data/opencc", "usr/share/opencc")\n}',
        "opencc symlink",
    )
    # Pin versionName cleanly on defaultConfig so git describe of upstream does not override it
    replace_exact(
        p,
        "        applicationId = appIdBase",
        f'        applicationId = appIdBase\n        versionName = "{VERSION_NAME}"',
        "versionName",
    )
    print("[gradle] Patched app/build.gradle.kts")


def patch_app_cmake(upstream: Path) -> None:
    p = upstream / "app/src/main/cpp/CMakeLists.txt"
    rime_block = """
# Embedded fcitx5-rime + librime (with Lua) for standalone Cangjie+ APK
find_package(ECM MODULE)
set(RIME_PLUGIN_CPP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../plugin/rime/src/main/cpp")
set(Rime_VERSION "1.12.0")
set(Rime_dependencies
        log
        "${PREBUILT_DIR}/glog/${ANDROID_ABI}/lib/libglog.a"
        "${PREBUILT_DIR}/leveldb/${ANDROID_ABI}/lib/libleveldb.a"
        "${PREBUILT_DIR}/lua/${ANDROID_ABI}/lib/liblua_static.a"
        "${PREBUILT_DIR}/marisa/${ANDROID_ABI}/lib/libmarisa.a"
        "${PREBUILT_DIR}/opencc/${ANDROID_ABI}/lib/libopencc.a"
        "${PREBUILT_DIR}/yaml-cpp/${ANDROID_ABI}/lib/libyaml-cpp.a"
        )
add_library(Rime_static STATIC IMPORTED)
set_target_properties(Rime_static PROPERTIES
        IMPORTED_LOCATION "${PREBUILT_DIR}/librime/${ANDROID_ABI}/lib/librime.a"
        INTERFACE_INCLUDE_DIRECTORIES "${PREBUILT_DIR}/librime/${ANDROID_ABI}/include"
        INTERFACE_LINK_LIBRARIES "${Rime_dependencies}"
        )
set(RIME_TARGET $<LINK_LIBRARY:WHOLE_ARCHIVE,Rime_static>)
set(RIME_DATA_DIR "${CMAKE_INSTALL_DATADIR}/rime-data")
set(_APP_LIB_OUT_DIR "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
add_subdirectory("${RIME_PLUGIN_CPP_DIR}/fcitx5-rime" "${CMAKE_CURRENT_BINARY_DIR}/fcitx5-rime")
set_target_properties(rime PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${_APP_LIB_OUT_DIR}")

install(FILES
        "${RIME_PLUGIN_CPP_DIR}/default.yaml"
        "${RIME_PLUGIN_CPP_DIR}/rime-essay/essay.txt"
        "${RIME_PLUGIN_CPP_DIR}/rime-prelude/key_bindings.yaml"
        "${RIME_PLUGIN_CPP_DIR}/rime-prelude/punctuation.yaml"
        "${RIME_PLUGIN_CPP_DIR}/rime-prelude/symbols.yaml"
        DESTINATION "${FCITX_INSTALL_DATADIR}/rime-data"
        COMPONENT prebuilt-assets
        )
install(DIRECTORY "${PREBUILT_DIR}/opencc/data/"
        DESTINATION "${FCITX_INSTALL_DATADIR}/opencc"
        COMPONENT prebuilt-assets
        )
"""
    text = p.read_text(encoding="utf-8")
    if "RIME_PLUGIN_CPP_DIR" in text:
        raise RuntimeError("CMakeLists.txt already patched")
    p.write_text(text.rstrip() + "\n" + rime_block, encoding="utf-8", newline="\n")
    print("[cmake] Embedded librime + fcitx5-rime + essay.txt + opencc in app/src/main/cpp/CMakeLists.txt")


def patch_strings(upstream: Path) -> None:
    res_dir = upstream / "app/src/main/res"
    for xml in sorted(res_dir.glob("values*/strings.xml")):
        text = xml.read_text(encoding="utf-8")
        new_text = re.sub(
            r'(<string name="app_name_release">)[^<]+(</string>)',
            r"\1倉頡+\2",
            text,
        )
        new_text = re.sub(
            r'(<string name="app_name_debug">)[^<]+(</string>)',
            r"\1倉頡+ (Debug)\2",
            new_text,
        )
        new_text = re.sub(
            r'(<string name="app_name_mainline_release">)[^<]+(</string>)',
            r"\1倉頡+\2",
            new_text,
        )
        if xml.parent.name == "values-zh-rTW":
            new_text = re.sub(
                r'(<string name="expanded_candidate_grid_span_count">)[^<]+(</string>)',
                r"\1候選每排字數（5～8 字）\2",
                new_text,
            )
        elif xml.parent.name == "values":
            new_text = re.sub(
                r'(<string name="expanded_candidate_grid_span_count">)[^<]+(</string>)',
                r"\1Candidates per row (5-8)\2",
                new_text,
            )
        if new_text != text:
            xml.write_text(new_text, encoding="utf-8", newline="\n")
    print("[strings] Updated app name to '倉頡+' and candidate row label")


def patch_themes(upstream: Path) -> None:
    preset_path = upstream / "app/src/main/java/org/fcitx/fcitx5/android/data/theme/ThemePreset.kt"
    # Approach 1: unified neutral dark charcoal keyboard body across all 5 themes;
    # switching themes cleanly changes the candidate highlight pill, accent underline/Enter key,
    # and soft colored root brackets ［字根］ — matching the desktop visual philosophy.
    cangjie_presets = """    // Cangjie+ 5 curated dark palettes (unified neutral charcoal keyboard + colored candidate/root accents)
    val CangjieIndigo = Theme.Builtin(
        name = "靛灰杏橘",
        isDark = true,
        backgroundColor = 0xff1b1d22,
        barColor = 0xff17191e,
        keyboardColor = 0xff1b1d22,
        keyBackgroundColor = 0xff282b33,
        keyTextColor = 0xfff0f0f0,
        candidateTextColor = 0xfff0f0f0,
        candidateLabelColor = 0xffb8b8b8,
        candidateCommentColor = 0xfff0c49e,
        altKeyBackgroundColor = 0xff21242b,
        altKeyTextColor = 0xff9ea5b5,
        accentKeyBackgroundColor = 0xff8b99e6,
        accentKeyTextColor = 0xff14161e,
        keyPressHighlightColor = 0x33ffffff,
        keyShadowColor = 0xff121318,
        popupBackgroundColor = 0xff34384c,
        popupTextColor = 0xffffffff,
        spaceBarColor = 0xff2d313a,
        dividerColor = 0x26ffffff,
        clipboardEntryColor = 0xff282b33,
        genericActiveBackgroundColor = 0xff34384c,
        genericActiveForegroundColor = 0xffffffff
    )

    val CangjieAmberSky = Theme.Builtin(
        name = "琥珀天藍",
        isDark = true,
        backgroundColor = 0xff1b1d22,
        barColor = 0xff17191e,
        keyboardColor = 0xff1b1d22,
        keyBackgroundColor = 0xff282b33,
        keyTextColor = 0xfff0f0f0,
        candidateTextColor = 0xfff0f0f0,
        candidateLabelColor = 0xffb8b8b8,
        candidateCommentColor = 0xffb2d6f5,
        altKeyBackgroundColor = 0xff21242b,
        altKeyTextColor = 0xff9ea5b5,
        accentKeyBackgroundColor = 0xffe2ab3d,
        accentKeyTextColor = 0xff1c170c,
        keyPressHighlightColor = 0x33ffffff,
        keyShadowColor = 0xff121318,
        popupBackgroundColor = 0xff3e3526,
        popupTextColor = 0xffffffff,
        spaceBarColor = 0xff2d313a,
        dividerColor = 0x26ffffff,
        clipboardEntryColor = 0xff282b33,
        genericActiveBackgroundColor = 0xff3e3526,
        genericActiveForegroundColor = 0xffffffff
    )

    val CangjieAmberSage = Theme.Builtin(
        name = "琥珀鼠尾草",
        isDark = true,
        backgroundColor = 0xff1b1d22,
        barColor = 0xff17191e,
        keyboardColor = 0xff1b1d22,
        keyBackgroundColor = 0xff282b33,
        keyTextColor = 0xfff0f0f0,
        candidateTextColor = 0xfff0f0f0,
        candidateLabelColor = 0xffb8b8b8,
        candidateCommentColor = 0xffb2e0c4,
        altKeyBackgroundColor = 0xff21242b,
        altKeyTextColor = 0xff9ea5b5,
        accentKeyBackgroundColor = 0xffdfa83e,
        accentKeyTextColor = 0xff1c170c,
        keyPressHighlightColor = 0x33ffffff,
        keyShadowColor = 0xff121318,
        popupBackgroundColor = 0xff3d3527,
        popupTextColor = 0xffffffff,
        spaceBarColor = 0xff2d313a,
        dividerColor = 0x26ffffff,
        clipboardEntryColor = 0xff282b33,
        genericActiveBackgroundColor = 0xff3d3527,
        genericActiveForegroundColor = 0xffffffff
    )

    val CangjieNavy = Theme.Builtin(
        name = "海軍陶土橘",
        isDark = true,
        backgroundColor = 0xff1b1d22,
        barColor = 0xff17191e,
        keyboardColor = 0xff1b1d22,
        keyBackgroundColor = 0xff282b33,
        keyTextColor = 0xfff0f0f0,
        candidateTextColor = 0xfff0f0f0,
        candidateLabelColor = 0xffb8b8b8,
        candidateCommentColor = 0xfff5be9f,
        altKeyBackgroundColor = 0xff21242b,
        altKeyTextColor = 0xff9ea5b5,
        accentKeyBackgroundColor = 0xff5c9fe0,
        accentKeyTextColor = 0xff0d1824,
        keyPressHighlightColor = 0x33ffffff,
        keyShadowColor = 0xff121318,
        popupBackgroundColor = 0xff254666,
        popupTextColor = 0xffffffff,
        spaceBarColor = 0xff2d313a,
        dividerColor = 0x26ffffff,
        clipboardEntryColor = 0xff282b33,
        genericActiveBackgroundColor = 0xff254666,
        genericActiveForegroundColor = 0xffffffff
    )

    val CangjieTeal = Theme.Builtin(
        name = "松石香檳金",
        isDark = true,
        backgroundColor = 0xff1b1d22,
        barColor = 0xff17191e,
        keyboardColor = 0xff1b1d22,
        keyBackgroundColor = 0xff282b33,
        keyTextColor = 0xfff0f0f0,
        candidateTextColor = 0xfff0f0f0,
        candidateLabelColor = 0xffb8b8b8,
        candidateCommentColor = 0xffebd2a4,
        altKeyBackgroundColor = 0xff21242b,
        altKeyTextColor = 0xff9ea5b5,
        accentKeyBackgroundColor = 0xff54a9ad,
        accentKeyTextColor = 0xff0d1c1d,
        keyPressHighlightColor = 0x33ffffff,
        keyShadowColor = 0xff121318,
        popupBackgroundColor = 0xff22454a,
        popupTextColor = 0xffffffff,
        spaceBarColor = 0xff2d313a,
        dividerColor = 0x26ffffff,
        clipboardEntryColor = 0xff282b33,
        genericActiveBackgroundColor = 0xff22454a,
        genericActiveForegroundColor = 0xffffffff
    )

"""
    replace_exact(
        preset_path,
        "object ThemePreset {\n\n    val MaterialLight = Theme.Builtin(",
        "object ThemePreset {\n\n" + cangjie_presets + "    val MaterialLight = Theme.Builtin(",
        "ThemePreset",
    )

    mgr_path = upstream / "app/src/main/java/org/fcitx/fcitx5/android/data/theme/ThemeManager.kt"
    replace_exact(
        mgr_path,
        "    val BuiltinThemes = listOf(\n        ThemePreset.MaterialLight,",
        "    val CangjieThemes = listOf(\n"
        "        ThemePreset.CangjieIndigo,\n"
        "        ThemePreset.CangjieAmberSky,\n"
        "        ThemePreset.CangjieAmberSage,\n"
        "        ThemePreset.CangjieNavy,\n"
        "        ThemePreset.CangjieTeal,\n"
        "    )\n\n"
        "    val BuiltinThemes = CangjieThemes + listOf(\n"
        "        ThemePreset.MaterialLight,",
        "BuiltinThemes",
    )
    replace_exact(
        mgr_path,
        "    val DefaultTheme = ThemePreset.PixelDark",
        "    val DefaultTheme = ThemePreset.CangjieIndigo",
        "DefaultTheme",
    )
    # Put our 5 Cangjie+ themes BEFORE MonetLight/MonetDark in the Theme picker!
    replace_exact(
        mgr_path,
        "    fun getAllThemes() = customThemes + monetThemes + BuiltinThemes",
        "    fun getAllThemes() = customThemes + BuiltinThemes + monetThemes",
        "getAllThemes ordering",
    )

    prefs_path = upstream / "app/src/main/java/org/fcitx/fcitx5/android/data/theme/ThemePrefs.kt"
    replace_exact(
        prefs_path,
        '    val followSystemDayNightTheme = switch(\n'
        '        R.string.follow_system_day_night_theme,\n'
        '        "follow_system_dark_mode",\n'
        '        true,',
        '    val followSystemDayNightTheme = switch(\n'
        '        R.string.follow_system_day_night_theme,\n'
        '        "follow_system_dark_mode",\n'
        '        false,',
        "followSystemDayNightTheme",
    )
    replace_exact(
        prefs_path,
        "        if (BuildConfig.DEBUG) ThemePreset.MaterialDark else ThemePreset.PixelDark,",
        "        ThemePreset.CangjieIndigo,",
        "darkModeTheme",
    )
    print("[themes] Configured Approach 1 unified charcoal keyboard + 5 short-named Cangjie+ dark themes")


def patch_preedit_ui(upstream: Path) -> None:
    p = upstream / "app/src/main/java/org/fcitx/fcitx5/android/input/preedit/PreeditUi.kt"
    replace_exact(
        p,
        "import android.text.Spanned\nimport android.text.SpannedString\nimport android.text.style.DynamicDrawableSpan",
        "import android.text.SpannableStringBuilder\n"
        "import android.text.Spanned\n"
        "import android.text.SpannedString\n"
        "import android.text.style.DynamicDrawableSpan\n"
        "import android.text.style.ForegroundColorSpan",
        "PreeditUi imports",
    )
    colorize_fn = """    private fun colorizeRootBrackets(src: CharSequence): CharSequence {
        if (src.isEmpty() || (!src.contains('［') && !src.contains('〔'))) {
            return src
        }
        val ssb = SpannableStringBuilder(src)
        ssb.setSpan(
            ForegroundColorSpan(theme.candidateTextColor),
            0,
            ssb.length,
            Spanned.SPAN_EXCLUSIVE_EXCLUSIVE
        )
        var i = 0
        while (i < ssb.length) {
            val close = when (ssb[i]) {
                '［' -> '］'
                '〔' -> '〕'
                else -> '\\u0000'
            }
            if (close != '\\u0000') {
                val end = ssb.indexOf(close, i + 1)
                if (end > i) {
                    ssb.setSpan(
                        ForegroundColorSpan(theme.candidateCommentColor),
                        i,
                        end + 1,
                        Spanned.SPAN_EXCLUSIVE_EXCLUSIVE
                    )
                    i = end + 1
                    continue
                }
            }
            i++
        }
        return ssb
    }

    private fun updateTextView(view: TextView, str: CharSequence, visible: Boolean) {
        view.text = if (visible) colorizeRootBrackets(str) else str
        view.visibility = if (visible) View.VISIBLE else View.GONE
    }"""
    replace_exact(
        p,
        "    private fun updateTextView(view: TextView, str: CharSequence, visible: Boolean) {\n"
        "        view.text = str\n"
        "        view.visibility = if (visible) View.VISIBLE else View.GONE\n"
        "    }",
        colorize_fn,
        "PreeditUi colorizeRootBrackets",
    )
    print("[preedit] Added two-color root bracket highlighting in PreeditUi.kt")


def patch_candidate_ui(upstream: Path) -> None:
    p = upstream / "app/src/main/java/org/fcitx/fcitx5/android/input/candidates/CandidateItemUi.kt"
    replace_exact(
        p,
        "import android.graphics.drawable.GradientDrawable",
        "import android.graphics.drawable.GradientDrawable\n"
        "import android.graphics.drawable.LayerDrawable\n"
        "import android.view.Gravity\n"
        "import splitties.dimensions.dp",
        "CandidateItemUi imports",
    )
    replace_exact(
        p,
        "    private val activeBackground = GradientDrawable().apply {\n"
        "        setColor(theme.genericActiveBackgroundColor)\n"
        "        cornerRadius = 8f\n"
        "    }",
        "    private val activeBackground = LayerDrawable(\n"
        "        arrayOf(\n"
        "            GradientDrawable().apply {\n"
        "                setColor(theme.genericActiveBackgroundColor)\n"
        "                cornerRadius = ctx.dp(6).toFloat()\n"
        "            },\n"
        "            GradientDrawable().apply {\n"
        "                setColor(theme.accentKeyBackgroundColor)\n"
        "                cornerRadius = ctx.dp(1).toFloat()\n"
        "            }\n"
        "        )\n"
        "    ).apply {\n"
        "        val padX = ctx.dp(6)\n"
        "        setLayerGravity(1, Gravity.BOTTOM or Gravity.FILL_HORIZONTAL)\n"
        "        setLayerHeight(1, ctx.dp(2))\n"
        "        setLayerInset(1, padX, 0, padX, ctx.dp(2))\n"
        "    }",
        "CandidateItemUi activeBackground",
    )
    print("[candidates] Enhanced active candidate pill + accent underline in CandidateItemUi.kt")


def patch_candidate_span_count(upstream: Path) -> None:
    prefs = upstream / "app/src/main/java/org/fcitx/fcitx5/android/data/prefs/AppPrefs.kt"
    replace_exact(
        prefs,
        '                "expanded_candidate_grid_span_count_portrait",\n'
        '                6,\n'
        '                R.string.landscape,\n'
        '                "expanded_candidate_grid_span_count_landscape",\n'
        '                8,\n'
        '                4,\n'
        '                12,',
        '                "expanded_candidate_grid_span_count_portrait",\n'
        '                8,\n'
        '                R.string.landscape,\n'
        '                "expanded_candidate_grid_span_count_landscape",\n'
        '                8,\n'
        '                5,\n'
        '                8,',
        "AppPrefs span count 5..8",
    )

    hc = upstream / "app/src/main/java/org/fcitx/fcitx5/android/input/candidates/horizontal/HorizontalCandidateComponent.kt"
    replace_exact(
        hc,
        "    override fun onCandidateUpdate(data: FcitxEvent.CandidateListEvent.Data) {",
        "    override fun onCandidateUpdate(data: FcitxEvent.CandidateListEvent.Data) {\n"
        "        if (fillStyle == AutoFillWidth && view.width > 0) {\n"
        "            val maxSpanCount = maxSpanCountPref.getValue().coerceIn(5, 8)\n"
        "            layoutMinWidth = view.width / maxSpanCount - dividerDrawable.intrinsicWidth\n"
        "        }",
        "HorizontalCandidateComponent live span width",
    )
    print("[span] Configured per-row candidate count default=8 with live 5/6/7/8 range")


def patch_status_area(upstream: Path) -> None:
    entry_kt = upstream / "app/src/main/java/org/fcitx/fcitx5/android/input/status/StatusAreaEntry.kt"
    replace_exact(
        entry_kt,
        "    class Android(label: String, icon: Int, val type: Type, active: Boolean = false) :\n"
        "        StatusAreaEntry(label, icon, active) {\n"
        "        enum class Type {\n"
        "            InputMethod,\n"
        "            ReloadConfig,\n"
        "            Keyboard,\n"
        "            ThemeList,\n"
        "            OneHandKeyboard\n"
        "        }\n"
        "    }",
        "    class Android(\n"
        "        label: String,\n"
        "        icon: Int,\n"
        "        val type: Type,\n"
        "        active: Boolean = false,\n"
        "        displayText: String? = null\n"
        "    ) : StatusAreaEntry(label, icon, active, displayText) {\n"
        "        enum class Type {\n"
        "            InputMethod,\n"
        "            ReloadConfig,\n"
        "            Keyboard,\n"
        "            ThemeList,\n"
        "            OneHandKeyboard,\n"
        "            CycleSpanCount,\n"
        "            CycleCangjieTheme,\n"
        "            OpenFullSettings\n"
        "        }\n"
        "    }",
        "StatusAreaEntry Android types",
    )

    win_kt = upstream / "app/src/main/java/org/fcitx/fcitx5/android/input/status/StatusAreaWindow.kt"
    replace_exact(
        win_kt,
        "    private fun renderEntries(actions: Array<Action>) {\n"
        "        adapter.entries = arrayOf(\n"
        "            *staticEntries(),\n"
        "            *Array(actions.size) { StatusAreaEntry.fromAction(actions[it]) }\n"
        "        )\n"
        "    }",
        "    private fun renderEntries(actions: Array<Action>) {\n"
        "        // Curated 2-row Cangjie+ quick settings panel (7 items, zero overflow):\n"
        "        // Row 1: 常用⇄擴充, 開啟/關閉聯想, 每排 5~8 字, 5 套配色輪切\n"
        "        // Row 2: 漢字⇄汉字, 單手鍵盤, 完整設定\n"
        "        val filtered = actions.filter {\n"
        "            it.name != \"rime-schema\" && it.name != \"rime\" && it.shortText != \"倉頡+\"\n"
        "        }\n"
        "        val simpActions = filtered.filter { it.shortText.contains('漢') || it.shortText.contains('汉') }\n"
        "        val primaryRime = filtered.filterNot { it in simpActions }\n"
        "\n"
        "        val spanCount = AppPrefs.getInstance().keyboard.expandedCandidateGridSpanCount.getValue().coerceIn(5, 8)\n"
        "        val spanEntry = StatusAreaEntry.Android(\n"
        "            label = \"每排 $spanCount 字\",\n"
        "            icon = 0,\n"
        "            type = StatusAreaEntry.Android.Type.CycleSpanCount,\n"
        "            active = false,\n"
        "            displayText = spanCount.toString()\n"
        "        )\n"
        "        val currentThemeName = ThemeManager.activeTheme.name.removePrefix(\"倉頡+ \")\n"
        "        val themeEntry = StatusAreaEntry.Android(\n"
        "            label = currentThemeName,\n"
        "            icon = R.drawable.ic_baseline_palette_24,\n"
        "            type = StatusAreaEntry.Android.Type.CycleCangjieTheme,\n"
        "            active = false\n"
        "        )\n"
        "        val oneHandEntry = StatusAreaEntry.Android(\n"
        "            label = \"單手鍵盤\",\n"
        "            icon = R.drawable.ic_baseline_keyboard_tab_24,\n"
        "            type = StatusAreaEntry.Android.Type.OneHandKeyboard,\n"
        "            active = service.isOneHandKeyboardEnabled()\n"
        "        )\n"
        "        val fullSettingsEntry = StatusAreaEntry.Android(\n"
        "            label = \"完整設定\",\n"
        "            icon = R.drawable.ic_baseline_settings_24,\n"
        "            type = StatusAreaEntry.Android.Type.OpenFullSettings,\n"
        "            active = false\n"
        "        )\n"
        "\n"
        "        val list = mutableListOf<StatusAreaEntry>()\n"
        "        primaryRime.forEach { list.add(StatusAreaEntry.fromAction(it)) }\n"
        "        list.add(spanEntry)\n"
        "        list.add(themeEntry)\n"
        "        simpActions.forEach { list.add(StatusAreaEntry.fromAction(it)) }\n"
        "        list.add(oneHandEntry)\n"
        "        list.add(fullSettingsEntry)\n"
        "        adapter.entries = list.toTypedArray()\n"
        "    }",
        "StatusAreaWindow renderEntries",
    )

    replace_exact(
        win_kt,
        "                        StatusAreaEntry.Android.Type.OneHandKeyboard -> {\n"
        "                            service.toggleOneHandKeyboard()\n"
        "                            renderEntries(fcitx.runImmediately { statusAreaActionsCached })\n"
        "                        }\n"
        "                    }",
        "                        StatusAreaEntry.Android.Type.OneHandKeyboard -> {\n"
        "                            service.toggleOneHandKeyboard()\n"
        "                            renderEntries(fcitx.runImmediately { statusAreaActionsCached })\n"
        "                        }\n"
        "                        StatusAreaEntry.Android.Type.CycleSpanCount -> {\n"
        "                            val kb = AppPrefs.getInstance().keyboard\n"
        "                            val cur = kb.expandedCandidateGridSpanCount.getValue()\n"
        "                            val next = when (cur) {\n"
        "                                8 -> 5\n"
        "                                5 -> 6\n"
        "                                6 -> 7\n"
        "                                else -> 8\n"
        "                            }\n"
        "                            kb.expandedCandidateGridSpanCount.setValue(next)\n"
        "                            kb.expandedCandidateGridSpanCountLandscape.setValue(next)\n"
        "                            renderEntries(fcitx.runImmediately { statusAreaActionsCached })\n"
        "                            Toast.makeText(service, \"候選每排：$next 字\", Toast.LENGTH_SHORT).show()\n"
        "                        }\n"
        "                        StatusAreaEntry.Android.Type.CycleCangjieTheme -> {\n"
        "                            val themes = ThemeManager.CangjieThemes\n"
        "                            val idx = themes.indexOfFirst { it.name == ThemeManager.activeTheme.name }\n"
        "                            val next = themes[(idx + 1) % themes.size]\n"
        "                            ThemeManager.prefs.followSystemDayNightTheme.setValue(false)\n"
        "                            ThemeManager.setNormalModeTheme(next)\n"
        "                            Toast.makeText(service, \"配色：${next.name}\", Toast.LENGTH_SHORT).show()\n"
        "                        }\n"
        "                        StatusAreaEntry.Android.Type.OpenFullSettings -> {\n"
        "                            AppUtil.launchMain(context)\n"
        "                        }\n"
        "                    }",
        "StatusAreaWindow click handlers",
    )
    print("[status] Customized 2-row Cangjie+ quick settings panel in StatusAreaWindow.kt")


def patch_main_and_about_settings(upstream: Path) -> None:
    main_frag = upstream / "app/src/main/java/org/fcitx/fcitx5/android/ui/main/MainFragment.kt"
    replace_exact(
        main_frag,
        '            addCategory("Fcitx") {',
        '            addCategory("倉頡+") {',
        "MainFragment category 1",
    )
    replace_exact(
        main_frag,
        '            addCategory("Android") {',
        '            addCategory("外觀與鍵盤") {',
        "MainFragment category 2",
    )
    replace_exact(
        main_frag,
        "                addDestinationPreference(\n"
        "                    R.string.plugins,\n"
        "                    R.drawable.ic_baseline_android_24,\n"
        "                    SettingsRoute.Plugin\n"
        "                )\n",
        "",
        "MainFragment hide plugins",
    )

    about_frag = upstream / "app/src/main/java/org/fcitx/fcitx5/android/ui/main/AboutFragment.kt"
    replace_exact(
        about_frag,
        "                    setOnPreferenceClickListener {\n"
        "                        startActivity(Intent(requireContext(), UpdateCheckActivity::class.java))\n"
        "                        true\n"
        "                    }",
        "                    // Disabled upstream Fcitx5 FX update checker in standalone Cangjie+ build",
        "AboutFragment disable update click",
    )
    replace_exact(
        about_frag,
        "    override fun onResume() {\n"
        "        super.onResume()\n"
        "        viewLifecycleOwner.lifecycleScope.launch {",
        "    override fun onResume() {\n"
        "        super.onResume()\n"
        "        currentVersionPreference?.summary = Const.versionName\n"
        "        return\n"
        "        viewLifecycleOwner.lifecycleScope.launch {",
        "AboutFragment disable upstream update fetch",
    )
    print("[settings] Cleaned MainFragment (hidden Plugins) and disabled upstream UpdateCheck in AboutFragment")


def patch_application_bootstrap(upstream: Path) -> None:
    dst = upstream / "app/src/main/java/org/fcitx/fcitx5/android/data/CangjieSeedInitializer.kt"
    shutil.copy2(APK_DIR / "CangjieSeedInitializer.kt", dst)

    app_kt = upstream / "app/src/main/java/org/fcitx/fcitx5/android/FcitxApplication.kt"
    replace_exact(
        app_kt,
        "import org.fcitx.fcitx5.android.data.clipboard.ClipboardManager",
        "import org.fcitx.fcitx5.android.data.CangjieSeedInitializer\n"
        "import org.fcitx.fcitx5.android.data.clipboard.ClipboardManager",
        "FcitxApplication import",
    )
    replace_exact(
        app_kt,
        "        AppPrefs.init(sharedPrefs)",
        "        CangjieSeedInitializer.seedIfNeeded(this, ctx, sharedPrefs)\n"
        "        AppPrefs.init(sharedPrefs)",
        "FcitxApplication seed call",
    )
    print("[seed] Wired CangjieSeedInitializer into FcitxApplication.onCreate()")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--upstream", required=True, help="Path to fcitx5-android-fx-continued checkout")
    args = parser.parse_args()
    upstream = Path(args.upstream).resolve()
    if not (upstream / "app/build.gradle.kts").is_file():
        raise FileNotFoundError(f"Not a valid fcitx5-android-fx checkout: {upstream}")

    build_seed_zip(upstream / "app/src/main/res/raw/cangjie_seed.zip")
    copy_icons(upstream)
    patch_versions(upstream)
    patch_app_gradle(upstream)
    patch_app_cmake(upstream)
    patch_strings(upstream)
    patch_themes(upstream)
    patch_preedit_ui(upstream)
    patch_candidate_ui(upstream)
    patch_candidate_span_count(upstream)
    patch_status_area(upstream)
    patch_main_and_about_settings(upstream)
    patch_application_bootstrap(upstream)
    print("[done] Cangjie+ Android standalone APK v1.1 overlay applied cleanly.")


if __name__ == "__main__":
    main()
