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
                }
            finally:
                rime.RimeFreeContext(C.byref(context))

        def key(sid, code):
            accepted = bool(rime.RimeProcessKey(sid, code, 0))
            rime.RimeProcessKey(sid, code, 1 << 30)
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
        expected_predictions = ["們", "國", "軍", "方", "等", "倆"]
        if args.all_predictions:
            expected_predictions.extend(["行我素", "輩", "人"])
        check("Traditional prediction contents across pages",
              predictions == expected_predictions, predictions)

        for confirm_key, label in ((32, "Space"), (0xFF0D, "Enter")):
            sid = session()
            type_code(sid, "hqi")
            check(label + " ordinary candidate", snapshot(sid)["candidates"][0] == "我", snapshot(sid))
            _, committed = key(sid, confirm_key)
            check(label + " commits Chinese", committed == "我", committed)
            state = snapshot(sid)
            check(label + " triggers Traditional prediction", "們" in state["candidates"], state)
            check(label + " five per page", state["page_size"] == 5, state)
            _, committed = key(sid, 49)
            check(label + " numeric prediction selection", bool(committed), committed)

        sid = session(False)
        type_code(sid, "hqi")
        _, committed = key(sid, 0xFF0D)
        check("Prediction disabled", committed == "我" and not snapshot(sid)["candidates"], snapshot(sid))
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
    finally:
        for sid in sessions:
            rime.RimeDestroySession(sid)
        rime.RimeFinalize()
        dll_directory.close()


if __name__ == "__main__":
    main()
