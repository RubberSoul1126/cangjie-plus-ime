-- Entry points for fcitx5-cangjie-plus isolated Rime engine (compatible with librime-lua on Ubuntu 22.04 / 24.04 / Debian 12+).
cj_caps_lock = require("cj_caps_lock")
cj_predict_linux = require("cj_predict_linux")
cj_committed_roots = require("cj_committed_roots")
local zhuyin = require("cj_zhuyin_lookup")
cj_zhuyin_processor = zhuyin.processor
cj_zhuyin_translator = zhuyin.translator
cj_zhuyin_filter = zhuyin.filter
cj_13k_star_key = require("cj_13k_star_key")
cj_13k_star = require("cj_13k_star")
ms_cangjie_space = require("ms_cangjie_space")
cj_error_beep_linux = require("cj_error_beep_linux")
cj_extended = require("cj_extended")
