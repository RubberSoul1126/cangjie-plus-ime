"""Check prediction integration with the installed Rime DLL and an isolated user dir."""

import argparse
import ctypes as C
import os
from pathlib import Path


class Traits(C.Structure):
    _fields_ = [
        ("data_size", C.c_int),
        ("shared_data_dir", C.c_char_p),
        ("user_data_dir", C.c_char_p),
        ("distribution_name", C.c_char_p),
        ("distribution_code_name", C.c_char_p),
        ("distribution_version", C.c_char_p),
        ("app_name", C.c_char_p),
        ("modules", C.POINTER(C.c_char_p)),
        ("min_log_level", C.c_int),
        ("log_dir", C.c_char_p),
        ("prebuilt_data_dir", C.c_char_p),
        ("staging_dir", C.c_char_p),
    ]


class Composition(C.Structure):
    _fields_ = [(name, C.c_int) for name in ("length", "cursor_pos", "sel_start", "sel_end")]
    _fields_ += [("preedit", C.c_char_p)]


class Candidate(C.Structure):
    _fields_ = [("text", C.c_char_p), ("comment", C.c_char_p), ("reserved", C.c_void_p)]


class Menu(C.Structure):
    _fields_ = [(name, C.c_int) for name in (
        "page_size", "page_no", "is_last_page", "highlighted_candidate_index", "num_candidates"
    )]
    _fields_ += [("candidates", C.POINTER(Candidate)), ("select_keys", C.c_char_p)]


class Context(C.Structure):
    _fields_ = [
        ("data_size", C.c_int), ("composition", Composition), ("menu", Menu),
        ("commit_text_preview", C.c_char_p), ("select_labels", C.POINTER(C.c_char_p)),
    ]


class Commit(C.Structure):
    _fields_ = [("data_size", C.c_int), ("text", C.c_char_p)]


def text(value):
    return value.decode("utf-8") if value else ""


def sized(struct_type):
    value = struct_type()
    value.data_size = C.sizeof(struct_type) - C.sizeof(C.c_int)
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--user-dir", type=Path, required=True)
    parser.add_argument("--install-dir", type=Path, required=True)
    parser.add_argument("--shared-data-dir", type=Path)
    parser.add_argument("--initial-state", choices=("on", "off"), default="off")
    parser.add_argument("--all-predictions", action="store_true")
    parser.add_argument("--root-preview", action="store_true")
    parser.add_argument("--candidate-roots", action="store_true")
    parser.add_argument("--shift-commit", action="store_true")
    parser.add_argument("--caps-lock", action="store_true")
    parser.add_argument("--verify-saved-state", choices=("on", "off"))
    parser.add_argument("--save-state", choices=("on", "off"))
    parser.add_argument("--save-via-api", choices=("on", "off"))
    args = parser.parse_args()
    user_dir = args.user_dir.resolve()
    live_dir = Path(os.environ["APPDATA"]) / "Rime"
    if user_dir == live_dir.resolve() or not (user_dir / "cangjie.custom.yaml").is_file():
        raise ValueError("Supply a separately prepared test user directory")

    dll_directory = os.add_dll_directory(str(args.install_dir))
    rime = C.CDLL(str(args.install_dir / "rime.dll"))
    session_type = C.c_size_t
    signatures = {
        "RimeSetup": (None, [C.POINTER(Traits)]),
        "RimeInitialize": (None, [C.POINTER(Traits)]),
        "RimeStartMaintenance": (C.c_int, [C.c_int]),
        "RimeJoinMaintenanceThread": (None, []),
        "RimeCreateSession": (session_type, []),
        "RimeDestroySession": (C.c_int, [session_type]),
        "RimeSelectSchema": (C.c_int, [session_type, C.c_char_p]),
        "RimeSetOption": (None, [session_type, C.c_char_p, C.c_int]),
        "RimeGetOption": (C.c_int, [session_type, C.c_char_p]),
        "RimeProcessKey": (C.c_int, [session_type, C.c_int, C.c_int]),
        "RimeSelectCandidate": (C.c_int, [session_type, C.c_size_t]),
        "RimeClearComposition": (None, [session_type]),
        "RimeGetContext": (C.c_int, [session_type, C.POINTER(Context)]),
        "RimeFreeContext": (C.c_int, [C.POINTER(Context)]),
        "RimeGetCommit": (C.c_int, [session_type, C.POINTER(Commit)]),
        "RimeFreeCommit": (C.c_int, [C.POINTER(Commit)]),
        "RimeFinalize": (None, []),
    }
    for name, (restype, argtypes) in signatures.items():
        function = getattr(rime, name)
        function.restype = restype
        function.argtypes = argtypes

    traits = sized(Traits)
    shared_data_dir = args.shared_data_dir or args.install_dir / "data"
    traits.shared_data_dir = str(shared_data_dir.resolve()).encode()
    traits.user_data_dir = str(user_dir).encode()
    traits.app_name = b"rime.cangjie_prediction_check"
    traits.min_log_level = 1
    traits.log_dir = str(user_dir).encode()
    rime.RimeSetup(C.byref(traits))
    rime.RimeInitialize(C.byref(traits))
    sessions = []
    try:
        if rime.RimeStartMaintenance(1):
            rime.RimeJoinMaintenanceThread()

        def session(prediction=True):
            sid = rime.RimeCreateSession()
            assert sid and rime.RimeSelectSchema(sid, b"cangjie"), "Schema did not deploy"
            sessions.append(sid)
            if prediction is not None:
                rime.RimeSetOption(sid, b"prediction", prediction)
            rime.RimeSetOption(sid, b"ascii_mode", 0)
            return sid

        def snapshot(sid):
            context = sized(Context)
            assert rime.RimeGetContext(sid, C.byref(context))
            try:
                return {
                    "preedit": text(context.composition.preedit),
                    "page_size": context.menu.page_size,
                    "page_no": context.menu.page_no,
                    "last_page": bool(context.menu.is_last_page),
                    "candidates": [text(context.menu.candidates[i].text)
                                   for i in range(context.menu.num_candidates)],
                    "comments": [text(context.menu.candidates[i].comment)
                                 for i in range(context.menu.num_candidates)],
                    "commit_preview": text(context.commit_text_preview),
                    "select_keys": text(context.menu.select_keys),
                }
            finally:
                rime.RimeFreeContext(C.byref(context))

        def key(sid, code, modifiers=0):
            accepted = bool(rime.RimeProcessKey(sid, code, modifiers))
            rime.RimeProcessKey(sid, code, modifiers | (1 << 30))
            commit = sized(Commit)
            output = ""
            if rime.RimeGetCommit(sid, C.byref(commit)):
                output = text(commit.text)
                rime.RimeFreeCommit(C.byref(commit))
            return accepted, output

        def type_code(sid, code):
            output = ""
            for char in code:
                _, committed = key(sid, ord(char))
                output += committed
            assert output == "", ("Unexpected commit while typing", code, output)

        def check(label, condition, details):
            assert condition, (label, details)
            print("PASS", label, details, flush=True)

        def check_candidate_roots():
            for prediction in (False, True):
                for code, expected, roots in (
                    ("hqi", "我", "竹手戈"),
                    ("yrzbn", "贏", "卜口月月弓"),
                    ("yr*bn", "贏", "卜口月月弓"),
                ):
                    for method in (32, 0xff0d, ord("1"), "api"):
                        sid = session(prediction)
                        type_code(sid, code)
                        if method == "api":
                            assert rime.RimeSelectCandidate(sid, 0)
                            commit = sized(Commit)
                            assert rime.RimeGetCommit(sid, C.byref(commit))
                            output = text(commit.text)
                            rime.RimeFreeCommit(C.byref(commit))
                        else:
                            _, output = key(sid, method)
                        check("Root hint follows exact Chinese commit", output == expected, output)
                        state = snapshot(sid)
                        if prediction:
                            check("Predictions have clean comments and normal page size",
                                  all(not c for c in state["comments"]) and state["page_size"] == 5, state)
                            check("Prediction labels remain numeric", state["select_keys"] != " ", state)
                        else:
                            check("Single-line hint has complete roots and blank candidate text",
                                  state["candidates"] == [""] and state["comments"] == [expected + "〔" + roots + "〕"] and
                                  not state["preedit"] and not state["commit_preview"], state)
                            check("Single-line hint supplies a blank label", state["select_keys"] == " ", state)
                        type_code(sid, "su")
                        check("Next code starts normal Cangjie composition",
                              snapshot(sid)["candidates"][0] == "己", snapshot(sid))
                        check("Next code restores numeric labels", snapshot(sid)["select_keys"] != " ", snapshot(sid))

            sid = session(False)
            type_code(sid, "hqi")
            key(sid, 0xff54)
            check("Completion commits the selected glyph", key(sid, 0xff0d)[1] == "犥", snapshot(sid))
            check("Completion retains the full code", snapshot(sid)["comments"] == ["犥〔竹手戈心火〕"], snapshot(sid))
            sid = session(True)
            type_code(sid, "hqi")
            key(sid, 32)
            _, output = key(sid, 49)
            check("Prediction selection commits the correct glyph",
                  output == "們", output)

            def idle_hint():
                sid = session(False)
                type_code(sid, "hqi")
                key(sid, 32)
                return sid

            for next_key, accepted, output in ((32, False, ""), (0xff0d, False, ""),
                                               (0xff08, False, ""), (0xff51, False, ""),
                                               (0xff1b, True, ""), (ord("."), True, "。")):
                sid = idle_hint()
                handled, committed = key(sid, next_key)
                state = snapshot(sid)
                check("Idle hint handles next key " + str(next_key),
                      handled == accepted and committed == output and not state["candidates"] and
                      state["select_keys"] != " ", (handled, committed, state))

            sid = idle_hint()
            rime.RimeClearComposition(sid)
            check("External reset clears the hint and blank label",
                  not snapshot(sid)["candidates"] and snapshot(sid)["select_keys"] != " ", snapshot(sid))
            sid = idle_hint()
            rime.RimeSetOption(sid, b"ascii_mode", 1)
            check("English mode clears the hint and blank label",
                  not snapshot(sid)["candidates"] and snapshot(sid)["select_keys"] != " ", snapshot(sid))
            window_a = idle_hint()
            window_b = session(False)
            type_code(window_b, "su")
            check("Another window keeps its normal labels",
                  snapshot(window_b)["select_keys"] != " " and snapshot(window_b)["candidates"][0] == "己",
                  snapshot(window_b))
            check("First window retains its unnumbered hint", snapshot(window_a)["select_keys"] == " ", snapshot(window_a))
            check("Numeric selection still chooses the second candidate", key(window_b, ord("2"))[1] == "已", snapshot(window_b))
            assert rime.RimeSelectCandidate(window_a, 0)
            commit = sized(Commit)
            has_commit = rime.RimeGetCommit(window_a, C.byref(commit))
            if has_commit:
                output = text(commit.text)
                rime.RimeFreeCommit(C.byref(commit))
            else:
                output = ""
            check("Selecting the display-only row cannot output roots or old text",
                  not output and not snapshot(window_a)["candidates"], snapshot(window_a))
            sid = idle_hint()
            toggle_prediction_from_menu(sid)
            check("F4 opened from the hint enables prediction", bool(rime.RimeGetOption(sid, b"prediction")), snapshot(sid))
            type_code(sid, "hqi")
            key(sid, 32)
            state = snapshot(sid)
            check("Prediction works with numeric labels after closing the hint's F4 menu",
                  "們" in state["candidates"] and state["select_keys"] != " ", state)
            sid = session(False)
            type_code(sid, "su")
            key(sid, 32)
            accepted, output = key(sid, ord("h"))
            check("Typing after homograph Space commits the previous glyph", output == "己", (accepted, output, snapshot(sid)))
            type_code(sid, "qi")
            check("The same key begins the next code after automatic confirmation",
                  snapshot(sid)["candidates"][0] == "我" and snapshot(sid)["select_keys"] != " ", snapshot(sid))
            check("Next character confirms normally after automatic confirmation", key(sid, 32)[1] == "我", snapshot(sid))
            fresh = session(False)
            expected = key(fresh, ord("1"))
            hinted = idle_hint()
            result = key(hinted, ord("1"))
            check("A digit after the hint behaves like a fresh input context", result == expected, (result, expected))

        def check_shift_commit():
            for shift_key, label in ((0xFFE1, "Left Shift"), (0xFFE2, "Right Shift")):
                for prediction in (False, True):
                    for code, waiting, highlighted in (
                        ("su", False, 0), ("su", True, 0),
                        ("su", False, 1), ("su", True, 1),
                        ("hqi", False, 0), ("yrzbn", False, 0),
                        ("yr*bn", False, 0), ("zxab", False, 0),
                    ):
                        sid = session(prediction)
                        type_code(sid, code)
                        if waiting:
                            check("First Space waits for homograph selection", not key(sid, 32)[1], snapshot(sid))
                        for _ in range(highlighted):
                            key(sid, 0xFF54)
                        expected = snapshot(sid)["candidates"][highlighted]
                        _, output = key(sid, shift_key)
                        state = snapshot(sid)
                        detail = (code, waiting, prediction, expected, output, state)
                        check(label + " commits the highlighted Chinese candidate", output == expected, detail)
                        check(label + " enters English with no remaining composition",
                              bool(rime.RimeGetOption(sid, b"ascii_mode")) and
                              not state["preedit"] and not state["candidates"], detail)
                        check(label + " lets the next English letter pass through",
                              key(sid, ord("a")) == (False, ""), snapshot(sid))
                        key(sid, shift_key)
                        type_code(sid, "su")
                        check(label + " returns to normal Chinese input",
                              not rime.RimeGetOption(sid, b"ascii_mode") and
                              key(sid, 0xFF0D)[1] == "己", snapshot(sid))

                sid = session(False)
                type_code(sid, "hz")
                check(label + " switches incomplete wildcard without output",
                      not key(sid, shift_key)[1] and bool(rime.RimeGetOption(sid, b"ascii_mode")) and
                      not snapshot(sid)["preedit"] and not snapshot(sid)["candidates"], snapshot(sid))
                sid = session(False)
                type_code(sid, "hqi")
                key(sid, 32)
                check(label + " dismisses committed roots without duplicate output",
                      not key(sid, shift_key)[1] and bool(rime.RimeGetOption(sid, b"ascii_mode")) and
                      not snapshot(sid)["candidates"], snapshot(sid))

            # Holding Shift for a symbol is not a tap to switch languages.
            sid = session(False)
            type_code(sid, "yr")
            rime.RimeProcessKey(sid, 0xFFE1, 0)
            _, output = key(sid, ord("*"), 1)
            rime.RimeProcessKey(sid, 0xFFE1, 1 << 30)
            type_code(sid, "bn")
            check("Shift+8 still enters a wildcard without committing early",
                  not output and not rime.RimeGetOption(sid, b"ascii_mode") and
                  "贏" in snapshot(sid)["candidates"], snapshot(sid))

        def check_caps_lock():
            for prediction in (False, True):
                for code, waiting, highlighted in (
                    ("hqi", False, 0), ("su", False, 0), ("su", True, 0),
                    ("su", True, 1), ("yrzbn", False, 0),
                    ("yr*bn", False, 0), ("zxab", False, 0),
                ):
                    sid = session(prediction)
                    for letter in code.upper():
                        accepted, output = key(sid, ord(letter), 2)
                        assert accepted and not output, (letter, output, snapshot(sid))
                    if waiting:
                        assert not key(sid, 32, 2)[1]
                    for _ in range(highlighted):
                        key(sid, 0xff54, 2)
                    before = snapshot(sid)
                    expected = before["candidates"][highlighted]
                    check("Caps on produces Cangjie candidates " + code,
                          bool(expected) and not rime.RimeGetOption(sid, b"ascii_mode"), before)
                    for mask in (0, 2):
                        _, output = key(sid, 0xffe5, mask)
                        check("Caps key preserves candidate and composition " + code,
                              not output and snapshot(sid) == before and
                              not rime.RimeGetOption(sid, b"ascii_mode"), snapshot(sid))
                    _, output = key(sid, 0xffe1, 2)
                    check("Shift commits the Caps-on highlighted candidate " + code,
                          output == expected and bool(rime.RimeGetOption(sid, b"ascii_mode")) and
                          not snapshot(sid)["candidates"], (output, expected, snapshot(sid)))
                    check("English capitals pass through normally", key(sid, ord("A"), 2) == (False, ""), snapshot(sid))
                    key(sid, 0xffe1, 2)
                    for letter in "HQI":
                        assert not key(sid, ord(letter), 2)[1]
                    check("Returning to Chinese with Caps on works", key(sid, 0xff0d, 2)[1] == "我", snapshot(sid))

            sid = session(False)
            type_code(sid, "s")
            key(sid, 0xffe5, 2)
            key(sid, ord("U"), 2)
            check("Accidental Caps in mid-code keeps earlier roots", key(sid, 0xff0d, 2)[1] == "己", snapshot(sid))
            sid = session(False)
            type_code(sid, "su")
            key(sid, 32)
            key(sid, 0xffe5, 2)
            _, output = key(sid, ord("H"), 2)
            check("Caps-on next root confirms a waiting homograph", output == "己", snapshot(sid))
            for letter in "QI":
                key(sid, ord(letter), 2)
            check("Caps-on next root also starts the next code", key(sid, 0xff0d, 2)[1] == "我", snapshot(sid))
            sid = session(False)
            for letter in "HQI":
                key(sid, ord(letter), 2)
            check("Caps-on punctuation confirms Chinese", key(sid, ord("."), 2)[1] == "我。", snapshot(sid))
            sid = session(False)
            for letter in "HZ":
                key(sid, ord(letter), 2)
            check("Caps-on incomplete wildcard remains display-only", snapshot(sid)["candidates"] == [""], snapshot(sid))
            check("Incomplete wildcard Enter cannot leak uppercase code", not key(sid, 0xff0d, 2)[1], snapshot(sid))

        def check_root_preview():
            sid = session(False)
            type_code(sid, "hqi")
            state = snapshot(sid)
            check("Prefix completion is available", state["candidates"][1] == "犥", state)
            key(sid, 0xff54)
            state = snapshot(sid)
            check("Highlight updates the full completion roots",
                  state["preedit"] == "hqi 犥〔竹手戈心火〕", state)
            _, output = key(sid, 0xff0d)
            check("Completion commit remembers the entire code",
                  output == "犥" and snapshot(sid)["preedit"] == "犥〔竹手戈心火〕", snapshot(sid))

            for prediction in (False, True):
                for code, expected, roots in (
                    ("hqi", "我", "竹手戈"),
                    ("yzn", "贏", "卜口月月弓"),
                    ("yr*bn", "贏", "卜口月月弓"),
                ):
                    sid = session(prediction)
                    type_code(sid, code)
                    state = snapshot(sid)
                    check("Root preview candidate comments are empty " + code,
                          all(not comment.strip() for comment in state["comments"]), state)
                    index = state["candidates"].index(expected)
                    # Highlight with navigation before the same API used by touch selection.
                    for _ in range(index):
                        key(sid, 0xff54)
                    state = snapshot(sid)
                    label = expected + "〔" + roots + "〕"
                    check("Highlighted candidate has full roots " + code,
                          label in state["preedit"], state)
                    assert rime.RimeSelectCandidate(sid, index)
                    commit = sized(Commit)
                    assert rime.RimeGetCommit(sid, C.byref(commit))
                    output = text(commit.text)
                    rime.RimeFreeCommit(C.byref(commit))
                    state = snapshot(sid)
                    check("Touch commit is exactly the selected character " + code,
                          output == expected, output)
                    check("Full roots remain after commit " + code,
                          state["preedit"] == label, state)
                    if prediction and expected == "我":
                        check("Root echo coexists with predictions",
                              state["candidates"][:2] == ["們", "的"], state)
                    if not prediction:
                        check("Root echo has no selectable candidate",
                              not state["candidates"] and not state["commit_preview"], state)
                    type_code(sid, "su")
                    state = snapshot(sid)
                    check("Next code replaces the committed roots " + code,
                          label not in state["preedit"] and state["candidates"][0] == "己", state)

            for method in (32, 0xff0d, ord("1")):
                sid = session(False)
                type_code(sid, "hqi")
                _, output = key(sid, method)
                state = snapshot(sid)
                check("Keyboard commit leaves roots " + str(method),
                      output == "我" and state["preedit"] == "我〔竹手戈〕", state)
                accepted, output = key(sid, 0xff0d)
                check("Enter after root echo passes through",
                      not accepted and not output and snapshot(sid)["preedit"] == "", snapshot(sid))

            sid = session(False)
            type_code(sid, "hqi")
            key(sid, 32)
            accepted, output = key(sid, 0xff08)
            check("Backspace after root echo passes through",
                  not accepted and not output and snapshot(sid)["preedit"] == "", snapshot(sid))

            sid = session(False)
            type_code(sid, "hqi")
            key(sid, 32)
            rime.RimeClearComposition(sid)
            check("External reset dismisses root echo", snapshot(sid)["preedit"] == "", snapshot(sid))

            for next_key, accepted, output in ((32, False, ""), (0xff51, False, ""),
                                               (0xff1b, True, ""), (ord("."), True, "。")):
                sid = session(False)
                type_code(sid, "hqi")
                key(sid, 32)
                handled, committed = key(sid, next_key)
                check("Idle hint handles next key " + str(next_key),
                      handled == accepted and committed == output and snapshot(sid)["preedit"] == "",
                      (handled, committed, snapshot(sid)))

            sid = session(False)
            type_code(sid, "hqi")
            key(sid, 32)
            rime.RimeSetOption(sid, b"ascii_mode", 1)
            check("API English mode clears the idle hint", snapshot(sid)["preedit"] == "", snapshot(sid))

            sid = session(False)
            type_code(sid, "hqi")
            key(sid, 32)
            type_code(sid, "zzzz")
            check("Invalid input cannot restore old roots",
                  "我〔竹手戈〕" not in snapshot(sid)["preedit"], snapshot(sid))

        def toggle_prediction_from_menu(sid):
            key(sid, 0xFFC1)  # F4
            state = snapshot(sid)
            check("F4 uses nine rows", state["page_size"] == 9, state)
            labels = ("關閉聯想", "開啟聯想")
            if not any(candidate in labels for candidate in state["candidates"]):
                # With one schema, Rime places the abbreviated folded options last.
                folded = len(state["candidates"]) - 1
                key(sid, ord("1") + folded)
                state = snapshot(sid)
            index = next(i for i, candidate in enumerate(state["candidates"])
                         if candidate in labels)
            check("Prediction option is on first page", index < 9, state)
            key(sid, ord("1") + index)

        if args.verify_saved_state:
            sid = session(None)
            enabled = args.verify_saved_state == "on"
            check("Prediction stays " + args.verify_saved_state + " after engine restart",
                  bool(rime.RimeGetOption(sid, b"prediction")) == enabled, snapshot(sid))
            return

        if args.save_state or args.save_via_api:
            sid = session(None)
            saved_state = args.save_state or args.save_via_api
            enabled = saved_state == "on"
            if args.save_via_api:
                rime.RimeSetOption(sid, b"prediction", enabled)
            elif bool(rime.RimeGetOption(sid, b"prediction")) != enabled:
                toggle_prediction_from_menu(sid)
            assert rime.RimeSelectSchema(sid, b"cangjie")
            check("Saved prediction " + saved_state,
                  bool(rime.RimeGetOption(sid, b"prediction")) == enabled, snapshot(sid))
            return

        sid = session(None)
        check("Prediction initially " + args.initial_state,
              bool(rime.RimeGetOption(sid, b"prediction")) == (args.initial_state == "on"), snapshot(sid))
        if args.initial_state == "on":
            toggle_prediction_from_menu(sid)
        toggle_prediction_from_menu(sid)
        check("F4 enables prediction", bool(rime.RimeGetOption(sid, b"prediction")), snapshot(sid))
        restored = session(None)
        check("Enabled preference survives a new session",
              bool(rime.RimeGetOption(restored, b"prediction")), snapshot(restored))
        toggle_prediction_from_menu(restored)
        check("F4 disables prediction", not rime.RimeGetOption(restored, b"prediction"), snapshot(restored))
        restored = session(None)
        check("Disabled preference survives a new session",
              not rime.RimeGetOption(restored, b"prediction"), snapshot(restored))

        window_a = session(None)
        window_b = session(None)
        check("Both existing windows start with prediction off",
              not rime.RimeGetOption(window_a, b"prediction") and
              not rime.RimeGetOption(window_b, b"prediction"), snapshot(window_b))
        toggle_prediction_from_menu(window_a)
        check("A enables prediction in existing B immediately",
              bool(rime.RimeGetOption(window_b, b"prediction")), snapshot(window_b))
        type_code(window_b, "hqi")
        key(window_b, 32)
        check("B can show synchronized predictions", "們" in snapshot(window_b)["candidates"], snapshot(window_b))
        toggle_prediction_from_menu(window_a)
        check("A disables prediction and clears B menu immediately",
              not rime.RimeGetOption(window_b, b"prediction") and
              not snapshot(window_b)["candidates"], snapshot(window_b))
        toggle_prediction_from_menu(window_b)
        check("B enables prediction in existing A immediately",
              bool(rime.RimeGetOption(window_a, b"prediction")), snapshot(window_a))
        type_code(window_b, "su")
        toggle_prediction_from_menu(window_a)
        check("Synchronizing off preserves B Cangjie composition",
              not rime.RimeGetOption(window_b, b"prediction") and
              snapshot(window_b)["candidates"][0] == "己", snapshot(window_b))
        key(window_b, 0xFF1B)
        rime.RimeSetOption(window_b, b"ascii_mode", 1)
        toggle_prediction_from_menu(window_a)
        check("Synchronizing on preserves B English mode",
              bool(rime.RimeGetOption(window_b, b"prediction")) and
              bool(rime.RimeGetOption(window_b, b"ascii_mode")), snapshot(window_b))
        newer_window = session(None)
        check("A new window inherits synchronized on state",
              bool(rime.RimeGetOption(newer_window, b"prediction")), snapshot(newer_window))
        toggle_prediction_from_menu(window_a)

        for code, expected, prediction in (("hqi", "我", "們"), ("yrzbn", "贏", "得")):
            sid = session()
            type_code(sid, code)
            assert rime.RimeSelectCandidate(sid, 0)
            committed = sized(Commit)
            assert rime.RimeGetCommit(sid, C.byref(committed))
            try:
                check("Candidate API commits " + code, text(committed.text) == expected, text(committed.text))
            finally:
                rime.RimeFreeCommit(C.byref(committed))
            check("Candidate API triggers prediction " + code,
                  prediction in snapshot(sid)["candidates"], snapshot(sid))

        sid = session()
        type_code(sid, "hqi")
        key(sid, 0xFF0D)
        predictions = snapshot(sid)["candidates"][:]
        key(sid, 0xFF56)  # Page_Down
        next_page = snapshot(sid)
        if next_page["page_no"] > 0:
            predictions.extend(next_page["candidates"])
        if args.root_preview:
            expected_prefix = ["們", "的", "們的", "是", "覺得", "想", "不", "要"]
            check("Traditional prediction contents across pages",
                  predictions[:len(expected_prefix)] == expected_prefix and len(predictions) > len(expected_prefix),
                  predictions)
        else:
            expected_predictions = ["們", "國", "軍", "方", "等", "倆"]
            if args.all_predictions:
                expected_predictions.extend(["行我素", "輩", "人"])
            check("Traditional prediction contents across pages",
                  predictions == expected_predictions, predictions)

        expected_page_size = 8 if args.root_preview else 5
        for confirm_key, label in ((32, "Space"), (0xFF0D, "Enter")):
            sid = session()
            type_code(sid, "hqi")
            check(label + " ordinary candidate", snapshot(sid)["candidates"][0] == "我", snapshot(sid))
            _, committed = key(sid, confirm_key)
            check(label + " commits Chinese", committed == "我", committed)
            state = snapshot(sid)
            check(label + " triggers Traditional prediction", "們" in state["candidates"], state)
            check(label + f" {expected_page_size} per page", state["page_size"] == expected_page_size, state)
            if args.root_preview:
                assert rime.RimeSelectCandidate(sid, 0)
                commit = sized(Commit)
                assert rime.RimeGetCommit(sid, C.byref(commit))
                committed = text(commit.text)
                rime.RimeFreeCommit(C.byref(commit))
                check(label + " touch prediction selection", committed == "們", committed)
            else:
                _, committed = key(sid, 49)
                check(label + " numeric prediction selection", bool(committed), committed)

        sid = session(False)
        type_code(sid, "hqi")
        _, committed = key(sid, 0xFF0D)
        check("Prediction disabled", committed == "我" and not any(snapshot(sid)["candidates"]), snapshot(sid))
        accepted, committed = key(sid, 0xFF0D)
        check("Idle Enter passes through", not accepted and not committed, (accepted, committed))

        for query in ("yrzbn", "yr*bn"):
            sid = session()
            type_code(sid, query)
            state = snapshot(sid)
            check(query + " wildcard", "贏" in state["candidates"], state)
            check(query + " Enter", key(sid, 0xFF0D)[1] == state["candidates"][0], snapshot(sid))

        for prediction in (False, True):
            sid = session(prediction)
            type_code(sid, "su")
            check("su homographs", "己" in snapshot(sid)["candidates"] and "已" in snapshot(sid)["candidates"], snapshot(sid))
            check("First Space waits", key(sid, 32)[1] == "", snapshot(sid))
            check("Second Space commits", key(sid, 32)[1] == "己", snapshot(sid))

        for punctuation, expected in ((".", "。"), (",", "，")):
            sid = session()
            type_code(sid, "hqi")
            _, committed = key(sid, ord(punctuation))
            # Some punctuation mappings offer a menu, resolved by Space.
            if snapshot(sid)["preedit"]:
                committed += key(sid, 32)[1]
            check("Punctuation after code " + punctuation, committed == "我" + expected, committed)

        sid = session()
        type_code(sid, "hqi")
        key(sid, 32)
        state = snapshot(sid)
        check("Prediction is available before next code", bool(state["candidates"]), state)
        type_code(sid, "su")
        check("Next code replaces prediction", snapshot(sid)["candidates"][0] == "己", snapshot(sid))

        sid = session()
        type_code(sid, "hqi")
        key(sid, 32)
        key(sid, 0xFF1B)
        check("Escape dismisses prediction", not snapshot(sid)["candidates"], snapshot(sid))

        for punctuation, expected in ((".", "。"), (",", "，")):
            sid = session()
            type_code(sid, "hqi")
            key(sid, 32)
            _, committed = key(sid, ord(punctuation))
            if snapshot(sid)["preedit"]:
                committed += key(sid, 32)[1]
            check("Punctuation dismisses unused prediction " + punctuation,
                  committed == expected, committed)

            sid = session()
            type_code(sid, "yrzbn")
            _, committed = key(sid, ord(punctuation))
            if snapshot(sid)["preedit"]:
                committed += key(sid, 32)[1]
            check("Wildcard followed by punctuation " + punctuation,
                  committed == "贏" + expected, committed)

        if args.root_preview:
            for dismiss_key, label in ((32, "Space"), (0xFF0D, "Enter"), (0xFF08, "BackSpace"),
                                       (ord("1"), "Digit 1"), (0xFFB1, "KP_1"), (0x0100FF1F, "Fullwidth ?")):
                sid = session()
                type_code(sid, "hqi")
                key(sid, 32)
                check(label + " starts with prediction", bool(snapshot(sid)["candidates"]), snapshot(sid))
                accepted, committed = key(sid, dismiss_key)
                state = snapshot(sid)
                check(label + " dismisses prediction and passes through",
                      not accepted and committed == "" and not state["candidates"] and state["preedit"] == "",
                      (accepted, committed, state))
            for punct_key, expected, label in ((ord("?"), "？", "ASCII ?"), (ord("!"), "！", "ASCII !")):
                sid = session()
                type_code(sid, "hqi")
                key(sid, 32)
                _, committed = key(sid, punct_key)
                if snapshot(sid)["preedit"]:
                    committed += key(sid, 32)[1]
                check(label + " dismisses prediction and outputs punctuation",
                      committed == expected, (committed, snapshot(sid)))
            sid = session()
            type_code(sid, "hqi")
            key(sid, 32)
            check("F12 starts with prediction", bool(snapshot(sid)["candidates"]), snapshot(sid))
            accepted, committed = key(sid, 0xFFC9)
            state = snapshot(sid)
            check("F12 clears prediction and is consumed",
                  accepted and committed == "" and not state["candidates"] and state["preedit"] == "",
                  (accepted, committed, state))
            sid = session()
            type_code(sid, "hqi")
            accepted, committed = key(sid, 0xFFC9)
            state = snapshot(sid)
            check("F12 preserves active Cangjie composition",
                  accepted and committed == "" and "我" in state["candidates"],
                  (accepted, committed, state))
        else:
            for confirm_key, label in ((32, "Space"), (0xFF0D, "Enter")):
                sid = session()
                type_code(sid, "hqi")
                key(sid, 32)
                _, committed = key(sid, confirm_key)
                check(label + " confirms first prediction", committed == "們", committed)

        sid = session()
        type_code(sid, "yrbbn")
        check("Five roots wait for confirmation", "贏" in snapshot(sid)["candidates"], snapshot(sid))

        sid = session()
        type_code(sid, "hz")
        state = snapshot(sid)
        check("Incomplete wildcard hint", state["candidates"] == [""], state)
        _, committed = key(sid, 0xFF0D)
        check("Incomplete wildcard Enter clears", committed == "", snapshot(sid))

        sid = session()
        type_code(sid, "zxab")
        check("ZX symbols", "，" in snapshot(sid)["candidates"], snapshot(sid))

        sid = session(False)
        type_code(sid, "`wo")
        check("Pinyin reverse lookup dependencies", "我" in snapshot(sid)["candidates"], snapshot(sid))

        for shift_key, label in ((0xFFE1, "Left Shift"), (0xFFE2, "Right Shift")):
            sid = session()
            type_code(sid, "hqi")
            key(sid, 32)
            check(label + " starts with predictions", bool(snapshot(sid)["candidates"]), snapshot(sid))
            accepted, committed = key(sid, shift_key)
            check(label + " enters English without committing a prediction",
                  bool(rime.RimeGetOption(sid, b"ascii_mode")) and not committed,
                  (accepted, committed, snapshot(sid)))
            check(label + " clears prediction menu", not snapshot(sid)["candidates"], snapshot(sid))
            check(label + " keeps the prediction preference",
                  bool(rime.RimeGetOption(sid, b"prediction")), snapshot(sid))
            key(sid, shift_key)
            check(label + " returns to Chinese", not rime.RimeGetOption(sid, b"ascii_mode"), snapshot(sid))
            type_code(sid, "hqi")
            key(sid, 32)
            check(label + " predictions work after returning", "們" in snapshot(sid)["candidates"], snapshot(sid))
            rime.RimeSetOption(sid, b"prediction", 0)
            check("Turning prediction off clears an existing menu", not snapshot(sid)["candidates"], snapshot(sid))

        sid = session()
        type_code(sid, "hqi")
        key(sid, 32)
        rime.RimeSetOption(sid, b"ascii_mode", 1)
        check("System-driven English switch clears predictions",
              bool(rime.RimeGetOption(sid, b"ascii_mode")) and not snapshot(sid)["candidates"], snapshot(sid))

        for _ in range(20):
            retired = session(None)
            assert rime.RimeDestroySession(retired)
            sessions.remove(retired)
        toggle_prediction_from_menu(window_a)
        check("Synchronization works after other sessions are destroyed",
              not rime.RimeGetOption(window_b, b"prediction"), snapshot(window_b))
        assert rime.RimeSelectSchema(window_b, b"cangjie")
        toggle_prediction_from_menu(window_a)
        check("Synchronization survives schema reinitialization",
              bool(rime.RimeGetOption(window_b, b"prediction")), snapshot(window_b))
        toggle_prediction_from_menu(window_a)
        if args.root_preview:
            check_root_preview()
        if args.candidate_roots:
            check_candidate_roots()
        if args.caps_lock:
            check_caps_lock()
        if args.shift_commit:
            check_shift_commit()
    finally:
        for sid in sessions:
            rime.RimeDestroySession(sid)
        rime.RimeFinalize()
        dll_directory.close()


if __name__ == "__main__":
    main()
