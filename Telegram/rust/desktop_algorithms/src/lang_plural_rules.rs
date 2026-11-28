/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
// Cardinal rules and category order from the pinned language runtime.
#[repr(u16)]
enum Shift {
    Zero,
    One,
    Two,
    Few,
    Many,
    Other,
}

type Choose = fn(i32, i32, i32, i32) -> Shift;

// The index is an opaque rule ID. Zero is the default on both sides of the ABI.
const RULE_AST: u8 = 0;
const RULE_OTHER: u8 = 1;
const RULE_FIL: u8 = 2;
const RULE_TZM: u8 = 3;
const RULE_IS: u8 = 4;
const RULE_MK: u8 = 5;
const RULE_AK: u8 = 6;
const RULE_AM: u8 = 7;
const RULE_HY: u8 = 8;
const RULE_SI: u8 = 9;
const RULE_BH: u8 = 10;
const RULE_AF: u8 = 11;
const RULE_DA: u8 = 12;
const RULE_LV: u8 = 13;
const RULE_KSH: u8 = 14;
const RULE_LAG: u8 = 15;
const RULE_KW: u8 = 16;
const RULE_BS: u8 = 17;
const RULE_SHI: u8 = 18;
const RULE_MO: u8 = 19;
const RULE_BE: u8 = 20;
const RULE_RU: u8 = 21;
const RULE_PL: u8 = 22;
const RULE_LT: u8 = 23;
const RULE_CS: u8 = 24;
const RULE_GD: u8 = 25;
const RULE_DSB: u8 = 26;
const RULE_SL: u8 = 27;
const RULE_HE: u8 = 28;
const RULE_MT: u8 = 29;
const RULE_GV: u8 = 30;
const RULE_BR: u8 = 31;
const RULE_GA: u8 = 32;
const RULE_AR: u8 = 33;
const RULE_CY: u8 = 34;

const RULES: [Choose; 35] = [
    choose_ast,
    choose_other,
    choose_fil,
    choose_tzm,
    choose_is,
    choose_mk,
    choose_ak,
    choose_am,
    choose_hy,
    choose_si,
    choose_bh,
    choose_af,
    choose_da,
    choose_lv,
    choose_ksh,
    choose_lag,
    choose_kw,
    choose_bs,
    choose_shi,
    choose_mo,
    choose_be,
    choose_ru,
    choose_pl,
    choose_lt,
    choose_cs,
    choose_gd,
    choose_dsb,
    choose_sl,
    choose_he,
    choose_mt,
    choose_gv,
    choose_br,
    choose_ga,
    choose_ar,
    choose_cy,
];

fn lookup(key: u64) -> Option<u8> {
    let bytes = key.to_be_bytes();
    let start = (key.leading_zeros() / 8) as usize;
    Some(match &bytes[start..] {
        b"" | b"ast" | b"ca" | b"nl" | b"en" | b"et" | b"pt-pt" | b"fi" | b"gl" | b"lg" | b"de"
        | b"io" | b"ia" | b"it" | b"sc" | b"scn" | b"sw" | b"sv" | b"ur" | b"fy" | b"ji"
        | b"yi" => RULE_AST,
        b"fil" | b"tl" => RULE_FIL,
        b"tzm" => RULE_TZM,
        b"is" => RULE_IS,
        b"mk" => RULE_MK,
        b"ak" | b"guw" | b"ln" | b"mg" | b"nso" | b"pa" | b"ti" | b"wa" => RULE_AK,
        b"am" | b"as" | b"bn" | b"gu" | b"hi" | b"kn" | b"mr" | b"fa" | b"zu" => RULE_AM,
        b"hy" | b"fr" | b"ff" | b"kab" | b"pt" => RULE_HY,
        b"si" => RULE_SI,
        b"bh" | b"bho" => RULE_BH,
        b"af" | b"sq" | b"asa" | b"az" | b"eu" | b"bem" | b"bez" | b"brx" | b"bg" | b"ckb"
        | b"ce" | b"chr" | b"cgg" | b"dv" | b"eo" | b"ee" | b"fo" | b"fur" | b"ka" | b"el"
        | b"ha" | b"haw" | b"hu" | b"kaj" | b"kkj" | b"kl" | b"ks" | b"kk" | b"ku" | b"ky"
        | b"lb" | b"jmc" | b"ml" | b"mas" | b"mgo" | b"mn" | b"nah" | b"ne" | b"nnh" | b"jgo"
        | b"nd" | b"no" | b"nb" | b"nn" | b"ny" | b"nyn" | b"or" | b"om" | b"os" | b"pap"
        | b"ps" | b"rm" | b"rof" | b"rwk" | b"ssy" | b"saq" | b"seh" | b"ksb" | b"sn" | b"sd"
        | b"xog" | b"so" | b"nr" | b"sdh" | b"st" | b"es" | b"ss" | b"gsw" | b"syr" | b"ta"
        | b"te" | b"teo" | b"tig" | b"ts" | b"tn" | b"tr" | b"tk" | b"kcg" | b"ug" | b"uz"
        | b"ve" | b"vo" | b"vun" | b"wae" | b"xh" => RULE_AF,
        b"da" => RULE_DA,
        b"lv" | b"prg" => RULE_LV,
        b"ksh" => RULE_KSH,
        b"lag" => RULE_LAG,
        b"kw" | b"smn" | b"iu" | b"smj" | b"naq" | b"se" | b"smi" | b"sms" | b"sma" => RULE_KW,
        b"bs" | b"hr" | b"sr" | b"sh" | b"sr-latn" => RULE_BS,
        b"shi" => RULE_SHI,
        b"mo" | b"ro-md" | b"ro" => RULE_MO,
        b"be" => RULE_BE,
        b"ru" | b"uk" => RULE_RU,
        b"pl" => RULE_PL,
        b"lt" => RULE_LT,
        b"cs" | b"sk" => RULE_CS,
        b"gd" => RULE_GD,
        b"dsb" | b"hsb" => RULE_DSB,
        b"sl" => RULE_SL,
        b"he" | b"iw" => RULE_HE,
        b"mt" => RULE_MT,
        b"gv" => RULE_GV,
        b"br" => RULE_BR,
        b"ga" => RULE_GA,
        b"ar" | b"ars" => RULE_AR,
        b"cy" => RULE_CY,
        _ => return None,
    })
}

#[no_mangle]
pub extern "C" fn td_lang_plural_rule(key: u64, parent: u64) -> u8 {
    lookup(key)
        .or_else(|| if parent == 0 { None } else { lookup(parent) })
        .unwrap_or(RULE_OTHER)
}

#[no_mangle]
pub extern "C" fn td_lang_plural_shift(
    rule: u8,
    use_language_rule: u8,
    n: i32,
    i: i32,
    v: i32,
    f: i32,
) -> u16 {
    let rule = if use_language_rule != 0 {
        rule
    } else {
        RULE_AST
    };
    let choose = RULES.get(usize::from(rule)).copied().unwrap_or(choose_ast);
    choose(n, i, v, f) as u16
}

// n is the absolute integer, or -1 for a fractional input. i is the
// absolute integer part. Qt supplies the trimmed decimal digits: v is their
// count and f their numeric value. The old w and t thus equal v and f.

fn choose_other(_: i32, _: i32, _: i32, _: i32) -> Shift {
    Shift::Other
}

fn choose_fil(_: i32, i: i32, v: i32, f: i32) -> Shift {
    if v == 0 {
        let mod10 = i % 10;
        if i == 1 || i == 2 || i == 3 {
            return Shift::One;
        } else if mod10 != 4 && mod10 != 6 && mod10 != 9 {
            return Shift::One;
        }
        return Shift::Other;
    }
    let mod10 = f % 10;
    if mod10 != 4 && mod10 != 6 && mod10 != 9 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_tzm(n: i32, _: i32, _: i32, _: i32) -> Shift {
    if n == 0 || n == 1 {
        return Shift::One;
    } else if n >= 11 && n <= 99 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_is(_: i32, i: i32, _: i32, f: i32) -> Shift {
    if f == 0 {
        let mod10 = i % 10;
        let mod100 = i % 100;
        if mod10 == 1 && mod100 != 11 {
            return Shift::One;
        }
        return Shift::Other;
    }
    Shift::One
}

fn choose_mk(_: i32, i: i32, v: i32, f: i32) -> Shift {
    if v == 0 {
        let mod10 = i % 10;
        let mod100 = i % 100;
        if mod10 == 1 && mod100 != 11 {
            return Shift::One;
        }
    }
    let mod10 = f % 10;
    let mod100 = f % 100;
    if mod10 == 1 && mod100 != 11 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_ak(n: i32, _: i32, _: i32, _: i32) -> Shift {
    if n == 0 || n == 1 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_am(n: i32, i: i32, _: i32, _: i32) -> Shift {
    if i == 0 || n == 1 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_hy(_: i32, i: i32, _: i32, _: i32) -> Shift {
    if i == 0 || i == 1 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_si(n: i32, i: i32, _: i32, f: i32) -> Shift {
    if n == 0 || n == 1 {
        return Shift::One;
    } else if i == 0 && f == 1 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_bh(n: i32, _: i32, _: i32, _: i32) -> Shift {
    // not documented
    if n == 0 || n == 1 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_af(n: i32, _: i32, _: i32, _: i32) -> Shift {
    if n == 1 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_ast(_: i32, i: i32, v: i32, _: i32) -> Shift {
    if i == 1 && v == 0 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_da(n: i32, i: i32, _: i32, f: i32) -> Shift {
    if n == 1 {
        return Shift::One;
    } else if f != 0 && (i == 0 || i == 1) {
        return Shift::One;
    }
    Shift::Other
}

fn choose_lv(n: i32, _: i32, v: i32, f: i32) -> Shift {
    let nmod10 = n % 10;
    let nmod100 = n % 100;
    let fmod10 = f % 10;
    let fmod100 = f % 100;
    if nmod10 == 0 {
        return Shift::Zero;
    } else if nmod100 >= 11 && nmod100 <= 19 {
        return Shift::Zero;
    } else if v == 2 && fmod100 >= 11 && fmod100 <= 19 {
        return Shift::Zero;
    } else if nmod10 == 1 && nmod100 != 11 {
        return Shift::One;
    } else if v == 2 && fmod10 == 1 && fmod100 != 11 {
        return Shift::One;
    } else if v != 2 && fmod10 == 1 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_ksh(n: i32, _: i32, _: i32, _: i32) -> Shift {
    if n == 0 {
        return Shift::Zero;
    } else if n == 1 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_lag(n: i32, i: i32, _: i32, _: i32) -> Shift {
    if n == 0 {
        return Shift::Zero;
    } else if n != 0 && (i == 0 || i == 1) {
        return Shift::One;
    }
    Shift::Other
}

fn choose_kw(n: i32, _: i32, _: i32, _: i32) -> Shift {
    if n == 1 {
        return Shift::One;
    } else if n == 2 {
        return Shift::Two;
    }
    Shift::Other
}

fn choose_bs(_: i32, i: i32, v: i32, f: i32) -> Shift {
    if v == 0 {
        let mod10 = i % 10;
        let mod100 = i % 100;
        if mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14) {
            return Shift::Few;
        } else if mod10 == 1 && mod100 != 11 {
            return Shift::One;
        }
        return Shift::Other;
    }
    let mod10 = f % 10;
    let mod100 = f % 100;
    if mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14) {
        return Shift::Few;
    } else if mod10 == 1 && mod100 != 11 {
        return Shift::One;
    }
    Shift::Other
}

fn choose_shi(n: i32, i: i32, _: i32, _: i32) -> Shift {
    if i == 0 || n == 1 {
        return Shift::One;
    } else if n >= 2 && n <= 10 {
        return Shift::Few;
    }
    Shift::Other
}

fn choose_mo(n: i32, i: i32, v: i32, _: i32) -> Shift {
    if v == 0 {
        let mod100 = n % 100;
        if i == 1 {
            return Shift::One;
        } else if n == 0 {
            return Shift::Few;
        } else if n != 1 && mod100 >= 1 && mod100 <= 19 {
            return Shift::Few;
        }
        return Shift::Other;
    }
    Shift::Few
}

fn choose_be(n: i32, _: i32, _: i32, _: i32) -> Shift {
    let mod10 = n % 10;
    let mod100 = n % 100;
    if mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14) {
        return Shift::Few;
    } else if mod10 == 1 && mod100 != 11 {
        return Shift::One;
    } else if mod10 == 0 {
        return Shift::Many;
    } else if mod10 >= 5 && mod10 <= 9 {
        return Shift::Many;
    } else if mod100 >= 11 && mod100 <= 14 {
        return Shift::Many;
    }
    Shift::Other
}

fn choose_ru(_: i32, i: i32, v: i32, _: i32) -> Shift {
    if v == 0 {
        let mod10 = i % 10;
        let mod100 = i % 100;
        if mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14) {
            return Shift::Few;
        } else if mod10 == 1 && mod100 != 11 {
            return Shift::One;
        }
        return Shift::Many;
    }
    Shift::Other
}

fn choose_pl(_: i32, i: i32, v: i32, _: i32) -> Shift {
    if v == 0 {
        if i == 1 {
            return Shift::One;
        }
        let mod10 = i % 10;
        let mod100 = i % 100;
        if mod10 >= 2 && mod10 <= 4 && (mod100 < 12 || mod100 > 14) {
            return Shift::Few;
        } else {
            return Shift::Many;
        }
    }
    Shift::Other
}

fn choose_lt(n: i32, _: i32, _: i32, f: i32) -> Shift {
    let mod10 = n % 10;
    let mod100 = n % 100;
    if mod10 >= 2 && mod10 <= 9 && (mod100 < 11 || mod100 > 19) {
        return Shift::Few;
    } else if mod10 == 1 && mod100 != 11 {
        return Shift::One;
    } else if f != 0 {
        return Shift::Many;
    }
    Shift::Other
}

fn choose_cs(_: i32, i: i32, v: i32, _: i32) -> Shift {
    if v == 0 {
        if i == 1 {
            return Shift::One;
        } else if i >= 2 && i <= 4 {
            return Shift::Few;
        }
        return Shift::Other;
    }
    Shift::Many
}

fn choose_gd(n: i32, _: i32, _: i32, _: i32) -> Shift {
    if n == 1 || n == 11 {
        return Shift::One;
    } else if n == 2 || n == 12 {
        return Shift::Two;
    } else if n >= 3 && n <= 10 {
        return Shift::Few;
    } else if n >= 13 && n <= 19 {
        return Shift::Few;
    }
    Shift::Other
}

fn choose_dsb(_: i32, i: i32, v: i32, f: i32) -> Shift {
    if v == 0 {
        let imod100 = i % 100;
        if imod100 == 1 {
            return Shift::One;
        } else if imod100 == 2 {
            return Shift::Two;
        } else if imod100 == 3 || imod100 == 4 {
            return Shift::Few;
        }
    }
    let fmod100 = f % 100;
    if fmod100 == 1 {
        return Shift::One;
    } else if fmod100 == 2 {
        return Shift::Two;
    } else if fmod100 == 3 || fmod100 == 4 {
        return Shift::Few;
    }
    Shift::Other
}

fn choose_sl(_: i32, i: i32, v: i32, _: i32) -> Shift {
    if v == 0 {
        let imod100 = i % 100;
        if imod100 == 3 || imod100 == 4 {
            return Shift::Few;
        } else if imod100 == 1 {
            return Shift::One;
        } else if imod100 == 2 {
            return Shift::Two;
        }
        return Shift::Other;
    }
    Shift::Few
}

fn choose_he(n: i32, i: i32, v: i32, _: i32) -> Shift {
    if v == 0 {
        if i == 1 {
            return Shift::One;
        } else if i == 2 {
            return Shift::Two;
        } else if n != 0 && n != 10 && n % 10 == 0 {
            return Shift::Many;
        }
        return Shift::Other;
    }
    Shift::Other
}

fn choose_mt(n: i32, _: i32, _: i32, _: i32) -> Shift {
    let mod100 = n % 100;
    if n == 1 {
        return Shift::One;
    } else if n == 0 {
        return Shift::Few;
    } else if mod100 >= 2 && mod100 <= 10 {
        return Shift::Few;
    } else if mod100 >= 11 && mod100 <= 19 {
        return Shift::Many;
    }
    Shift::Other
}

fn choose_gv(_: i32, i: i32, v: i32, _: i32) -> Shift {
    if v == 0 {
        let mod10 = i % 10;
        let mod20 = i % 20;
        if mod10 == 1 {
            return Shift::One;
        } else if mod10 == 2 {
            return Shift::Two;
        } else if mod20 == 0 {
            return Shift::Few;
        }
        return Shift::Other;
    }
    Shift::Many
}

fn choose_br(n: i32, _: i32, _: i32, _: i32) -> Shift {
    let mod10 = n % 10;
    let mod100 = n % 100;
    if mod10 == 1 && mod100 != 11 && mod100 != 71 && mod100 != 91 {
        return Shift::One;
    } else if mod10 == 2 && mod100 != 12 && mod100 != 72 && mod100 != 92 {
        return Shift::Two;
    } else if (mod10 == 3 || mod10 == 4 || mod10 == 9)
        && (mod100 < 10 || mod100 > 19)
        && (mod100 < 70 || mod100 > 79)
        && (mod100 < 90 || mod100 > 99)
    {
        return Shift::Few;
    } else if n != 0 && n % 1_000_000 == 0 {
        return Shift::Many;
    }
    Shift::Other
}

fn choose_ga(n: i32, _: i32, _: i32, _: i32) -> Shift {
    if n == 1 {
        return Shift::One;
    } else if n == 2 {
        return Shift::Two;
    } else if n >= 3 && n <= 6 {
        return Shift::Few;
    } else if n >= 7 && n <= 10 {
        return Shift::Many;
    }
    Shift::Other
}

fn choose_ar(n: i32, _: i32, _: i32, _: i32) -> Shift {
    if n == 0 {
        return Shift::Zero;
    } else if n == 1 {
        return Shift::One;
    } else if n == 2 {
        return Shift::Two;
    } else if n < 0 {
        return Shift::Other;
    }
    let mod100 = n % 100;
    if mod100 >= 3 && mod100 <= 10 {
        return Shift::Few;
    } else if mod100 >= 11 && mod100 <= 99 {
        return Shift::Many;
    }
    Shift::Other
}

fn choose_cy(n: i32, _: i32, _: i32, _: i32) -> Shift {
    if n == 0 {
        return Shift::Zero;
    } else if n == 1 {
        return Shift::One;
    } else if n == 2 {
        return Shift::Two;
    } else if n == 3 {
        return Shift::Few;
    } else if n == 6 {
        return Shift::Many;
    }
    Shift::Other
}
