/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 * Cangjie+ Android standalone first-run seed initializer.
 */
package org.fcitx.fcitx5.android.data

import android.content.Context
import android.content.SharedPreferences
import android.os.Build
import androidx.core.content.edit
import org.fcitx.fcitx5.android.R
import org.fcitx.fcitx5.android.utils.userManager
import timber.log.Timber
import java.io.File
import java.util.zip.ZipInputStream

object CangjieSeedInitializer {

    private const val KEY_SEED_VERSION = "cangjie_seed_version"
    private const val CURRENT_SEED_VERSION = 1101
    const val DEFAULT_THEME_NAME = "靛灰杏橘"

    fun seedIfNeeded(app: Context, directBootCtx: Context, prefs: SharedPreferences) {
        val current = prefs.getInt(KEY_SEED_VERSION, 0)
        if (current >= CURRENT_SEED_VERSION) {
            return
        }

        // 1. Seed curated Cangjie+ preferences on first install only (never clobber user tweaks).
        if (current == 0) {
            seedDefaultPreferences(prefs)
        } else {
            migrateLegacyThemeNames(prefs)
        }

        // 2. Skip external files extraction while device is still locked in Direct Boot mode.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.N && !app.userManager.isUserUnlocked) {
            Timber.i("CangjieSeedInitializer: waiting for user unlock before unpacking seed")
            return
        }

        val externalDir = directBootCtx.getExternalFilesDir(null) ?: directBootCtx.filesDir
        try {
            unpackSeedArchive(app, externalDir, isUpgrade = current > 0)
            prefs.edit(commit = true) {
                putInt(KEY_SEED_VERSION, CURRENT_SEED_VERSION)
            }
            Timber.i("CangjieSeedInitializer: unpacked seed version $CURRENT_SEED_VERSION to ${externalDir.absolutePath}")
        } catch (e: Exception) {
            Timber.e(e, "CangjieSeedInitializer: failed to unpack seed archive")
        }
    }

    private fun migrateLegacyThemeNames(prefs: SharedPreferences) {
        prefs.edit(commit = true) {
            for (k in listOf("normal_mode_theme", "dark_mode_theme")) {
                val v = prefs.getString(k, null)
                if (v != null && v.startsWith("倉頡+ ")) {
                    putString(k, v.removePrefix("倉頡+ "))
                }
            }
        }
    }

    private fun seedDefaultPreferences(prefs: SharedPreferences) {
        prefs.edit(commit = true) {
            fun putStringIfMissing(k: String, v: String) {
                if (!prefs.contains(k)) putString(k, v)
            }
            fun putIntIfMissing(k: String, v: Int) {
                if (!prefs.contains(k)) putInt(k, v)
            }
            fun putBoolIfMissing(k: String, v: Boolean) {
                if (!prefs.contains(k)) putBoolean(k, v)
            }

            // Theme: default to Cangjie+ Indigo Apricot (Scheme E) dark theme
            putStringIfMissing("normal_mode_theme", DEFAULT_THEME_NAME)
            putStringIfMissing("dark_mode_theme", DEFAULT_THEME_NAME)
            putBoolIfMissing("follow_system_dark_mode", false)

            // Candidate bar & grid: default 8 per row (switchable 5 / 6 / 7 / 8)
            putStringIfMissing("horizontal_candidate_style", "AutoFillWidth")
            putStringIfMissing("expanded_candidate_style", "Grid")
            putIntIfMissing("expanded_candidate_grid_span_count_portrait", 8)
            putIntIfMissing("expanded_candidate_grid_span_count_landscape", 8)
            putIntIfMissing("candidates_window_font_size", 22)
            putIntIfMissing("candidate_highlight_radius", 2)
            putStringIfMissing("virtual_keyboard_candidates_position", "TopLeft")
            putStringIfMissing("show_candidates_window", "InputDevice")
            putStringIfMissing("candidates_window_orientation", "Automatic")

            // Keyboard layout & feel (matching curated Cangjie+ Android config)
            putStringIfMissing("text_keyboard_layout_profile", "default")
            putStringIfMissing("swipe_symbol_behavior", "Down")
            putStringIfMissing("punctuation_position", "Bottom")
            putBoolIfMissing("key_border", true)
            putBoolIfMissing("key_border_stroke", true)
            putBoolIfMissing("special_key_oval_shape", false)
            putIntIfMissing("keyboard_height_percent", 25)
            putIntIfMissing("keyboard_height_percent_landscape", 49)
            putStringIfMissing("keyboard_height_percent_base", "DisplayMetrics")
            putIntIfMissing("key_horizontal_margin", 3)
            putIntIfMissing("key_horizontal_margin_landscape", 4)
            putIntIfMissing("key_vertical_margin", 6)
            putIntIfMissing("key_vertical_margin_landscape", 6)
            putIntIfMissing("keyboard_side_padding", 8)
            putIntIfMissing("keyboard_side_padding_landscape", 10)
            putIntIfMissing("keyboard_bottom_padding", 0)
            putIntIfMissing("keyboard_bottom_padding_landscape", 0)
            putBoolIfMissing("popup_on_key_press", true)
            putBoolIfMissing("space_swipe_move_cursor", true)
            putStringIfMissing("space_long_press_behavior", "None")
            putStringIfMissing("space_key_label_mode", "SubModeOnly")
            putBoolIfMissing("toolbar_manually_toggled", true)
            putBoolIfMissing("toolbar_num_row_on_password", true)
            putBoolIfMissing("hide_key_config", true)
            putBoolIfMissing("show_voice_input_button", false)
            putBoolIfMissing("show_lang_switch_key", true)
            putStringIfMissing("lang_switch_key_behavior", "Enumerate")
            putBoolIfMissing("reset_keyboard_on_focus_change", true)
            putBoolIfMissing("inline_suggestions", true)
            putStringIfMissing("haptic_on_keypress", "FollowingSystem")
            putStringIfMissing("sound_on_keypress", "FollowingSystem")
            putBoolIfMissing("key_ripple_effect", false)
            putBoolIfMissing("allow_original_plugins", false)
            putBoolIfMissing("settings_initialized", true)
        }
    }

    private fun unpackSeedArchive(app: Context, targetRoot: File, isUpgrade: Boolean) {
        targetRoot.mkdirs()
        val canonicalRoot = targetRoot.canonicalPath + File.separator

        // Clear compiled Rime binaries on upgrade so updated schemas/dicts redeploy cleanly.
        if (isUpgrade) {
            File(targetRoot, "data/rime/build").deleteRecursively()
        }

        app.resources.openRawResource(R.raw.cangjie_seed).use { rawStream ->
            ZipInputStream(rawStream.buffered()).use { zis ->
                var entry = zis.nextEntry
                while (entry != null) {
                    val rel = entry.name.trimStart('/')
                    if (rel.isNotEmpty() && !entry.isDirectory) {
                        val outFile = File(targetRoot, rel)
                        if (!outFile.canonicalPath.startsWith(canonicalRoot)) {
                            throw SecurityException("Blocked zip entry outside target root: $rel")
                        }
                        // Preserve user's personal Rime option toggles (e.g. prediction/extended) on upgrade.
                        val preserveExisting = (rel == "data/rime/user.yaml") && outFile.exists()
                        if (!preserveExisting) {
                            outFile.parentFile?.mkdirs()
                            outFile.outputStream().use { out ->
                                zis.copyTo(out)
                            }
                        }
                    }
                    zis.closeEntry()
                    entry = zis.nextEntry
                }
            }
        }
    }
}
