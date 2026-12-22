#pragma once

#include <string>

namespace sss::gui {

enum class LangMode {
    System = 0, // Follow System
    ZhCN   = 1, // 简体中文
    ZhTW   = 2, // 繁體中文
    EnUS   = 3, // English
    RuRU   = 4, // Русский
    EsES   = 5, // Español
    PtBR   = 6, // Português
    FrFR   = 7, // Français
    DeDE   = 8, // Deutsch
    JaJP   = 9, // 日本語
    KoKR   = 10, // 한국어
};

enum class ActiveLang {
    ZhCN = 0,
    ZhTW = 1,
    EnUS = 2,
    RuRU = 3,
    EsES = 4,
    PtBR = 5,
    FrFR = 6,
    DeDE = 7,
    JaJP = 8,
    KoKR = 9,
};

struct LangStrings {
    ActiveLang lang = ActiveLang::ZhCN;

    // Header
    const wchar_t* btn_about;
    const wchar_t* btn_language;
    const wchar_t* lang_system;
    const wchar_t* lang_zh_cn;
    const wchar_t* lang_zh_tw;
    const wchar_t* lang_en;
    const wchar_t* lang_fr;
    const wchar_t* lang_de;
    const wchar_t* lang_ja;
    const wchar_t* lang_kr;
    const wchar_t* lang_pt;
    const wchar_t* lang_ru;
    const wchar_t* lang_es;

    // About dialog
    const wchar_t* about_title;
    const wchar_t* about_version_prefix;
    const wchar_t* about_arch_prefix;
    const wchar_t* about_author;
    const wchar_t* about_repo_prefix;
    const wchar_t* about_ok;

    // Tabs
    const wchar_t* tab_split;
    const wchar_t* tab_restore;
    const wchar_t* tab_keyrestore;

    // Common
    const wchar_t* lbl_outdir;
    const wchar_t* btn_browse;
    const wchar_t* btn_clear;
    const wchar_t* status_ready;

    // Split tab
    const wchar_t* split_sec1;
    const wchar_t* btn_add_files;
    const wchar_t* btn_add_folder;
    const wchar_t* btn_remove;
    const wchar_t* split_sec2;
    const wchar_t* lbl_preset;
    const wchar_t* preset_labels[7];
    const wchar_t* lbl_k;
    const wchar_t* lbl_n;
    const wchar_t* lbl_compress;
    const wchar_t* comp_labels[4];
    const wchar_t* split_sec3;
    const wchar_t* lbl_enc;
    const wchar_t* enc_labels[4];
    const wchar_t* lbl_pass1;
    const wchar_t* lbl_pass2;
    const wchar_t* lbl_kdf;
    const wchar_t* kdf_labels[3];
    const wchar_t* lbl_keyfile_path;
    const wchar_t* btn_choose_loc;
    const wchar_t* lbl_keydir;
    const wchar_t* lbl_kk;
    const wchar_t* lbl_nk;
    const wchar_t* chk_also_key;
    const wchar_t* btn_start_split;

    // Restore files tab
    const wchar_t* rst_sec1;
    const wchar_t* btn_scan_dir;
    const wchar_t* btn_add_shards;
    const wchar_t* btn_verify_dir;
    const wchar_t* rst_sec2;
    const wchar_t* rst_sec3;
    const wchar_t* lbl_rst_pass;
    const wchar_t* lbl_rst_keyfile;
    const wchar_t* btn_pick_ssskey;
    const wchar_t* lbl_rst_keyshards;
    const wchar_t* btn_pick_ssskey_shards;
    const wchar_t* btn_restore_run;
    const wchar_t* rst_idle_info;
    const wchar_t* rst_empty_info;
    const wchar_t* rst_no_sel_info;
    const wchar_t* rst_path_missing_info;

    // Key restore tab
    const wchar_t* krst_sec1;
    const wchar_t* krst_sec2;
    const wchar_t* krst_sec3;
    const wchar_t* btn_keyrestore_run;
    const wchar_t* krst_idle_info;
    const wchar_t* krst_empty_info;
    const wchar_t* krst_path_missing_info;

    // Encryption & compression short labels (for Restore group listbox / info)
    const wchar_t* enc_short_none;
    const wchar_t* enc_short_pass;
    const wchar_t* enc_short_single;
    const wchar_t* enc_short_sharded;
    const wchar_t* comp_short_labels[5]; // Store, Fast, Standard, Max, Unknown

    // Dialog titles
    const wchar_t* dlg_pick_split_files;
    const wchar_t* dlg_pick_split_folder;
    const wchar_t* dlg_pick_single_key_out;
    const wchar_t* dlg_pick_key_shards_dir;
    const wchar_t* dlg_pick_sss_dir;
    const wchar_t* dlg_pick_sss_shards;
    const wchar_t* dlg_pick_ssskey_file;
    const wchar_t* dlg_pick_ssskey_dir;
    const wchar_t* dlg_pick_restore_outdir;
    const wchar_t* dlg_pick_key_shards_scan_dir;
    const wchar_t* dlg_pick_one_keyshard;
    const wchar_t* dlg_save_restored_key;

    // File dialog filters
    const wchar_t* flt_sss_file;
    const wchar_t* flt_ssskey_file;
    const wchar_t* flt_ssskey_any;
    const wchar_t* flt_ssskey_shards;
    const wchar_t* flt_all_files;

    // Status & validation messages
    const wchar_t* err_digits_only;
    const wchar_t* err_pass_chars_only;
    const wchar_t* err_n_range;
    const wchar_t* err_k_range;
    const wchar_t* err_k_gt_n;
    const wchar_t* err_nk_range;
    const wchar_t* err_kk_range;
    const wchar_t* err_kk_gt_nk;
    const wchar_t* err_add_input_first;
    const wchar_t* err_specify_outdir;
    const wchar_t* err_enter_pass;
    const wchar_t* err_pass_mismatch;
    const wchar_t* err_specify_single_key;
    const wchar_t* err_select_archive_first;
    const wchar_t* err_insufficient_shards;
    const wchar_t* err_specify_keyfile_or_dir;
    const wchar_t* err_keyfile_missing;
    const wchar_t* err_keydir_missing;
    const wchar_t* err_no_keyshards_in_dir;
    const wchar_t* err_no_valid_keyshards_in_path;
    const wchar_t* err_insufficient_key_shards;
    const wchar_t* err_mismatched_key_shards;
    const wchar_t* err_verify_select_first;
    const wchar_t* err_verify_key_select_first;
    const wchar_t* err_select_key_group_first;
    const wchar_t* err_keyrestore_specify_out;
    const wchar_t* err_output_is_dir;
    const wchar_t* err_outdir_not_exist;
    const wchar_t* err_path_not_exist;
    const wchar_t* err_no_shards_in_dir;
    const wchar_t* err_no_shards_in_path;
    const wchar_t* err_no_shards_in_files;
    const wchar_t* err_shell_not_changed;
    const wchar_t* err_generic;
    const wchar_t* err_invalid_arg;
    const wchar_t* err_file_not_found;
    const wchar_t* err_io;
    const wchar_t* err_core_insufficient;
    const wchar_t* err_corrupted_shard;
    const wchar_t* err_mismatched_shards;
    const wchar_t* err_wrong_pass_or_key;
    const wchar_t* err_auth_tag;
    const wchar_t* err_decompress;
    const wchar_t* err_aont;
    const wchar_t* err_rs;
    const wchar_t* err_cancelled;
    const wchar_t* err_security;
    const wchar_t* err_crypto;
    const wchar_t* err_format;
    const wchar_t* err_already_exists;
    const wchar_t* err_internal;

    // Progress & completion messages
    const wchar_t* msg_processing;
    const wchar_t* msg_large_shard_wait;
    const wchar_t* msg_split_done_prefix;
    const wchar_t* msg_split_done_shards;
    const wchar_t* msg_split_done_suffix;
    const wchar_t* msg_split_done_keyfile;
    const wchar_t* msg_split_done_keyshards_prefix;
    const wchar_t* msg_split_done_keyshards_suffix;
    const wchar_t* msg_restore_done_prefix;
    const wchar_t* msg_restore_done_mid;
    const wchar_t* msg_restore_done_suffix;
    const wchar_t* msg_restore_done_unit;
    const wchar_t* msg_keyrestore_done_prefix;
    const wchar_t* msg_keyrestore_done_mid;
    const wchar_t* msg_keyrestore_done_suffix;
    const wchar_t* msg_auto_restored_key_prefix;
    const wchar_t* msg_quick_split_ready;
    const wchar_t* msg_shell_installed;
    const wchar_t* msg_shell_uninstalled;

    // Verification messages
    const wchar_t* msg_verify_archive_prefix;
    const wchar_t* msg_verify_archive_mid;
    const wchar_t* msg_verify_archive_pass;
    const wchar_t* msg_verify_no_corrupt;
    const wchar_t* msg_verify_corrupt_mid;
    const wchar_t* msg_verify_corrupt_suffix;
    const wchar_t* msg_verify_no_checkable_shards;

    const wchar_t* msg_verify_key_prefix;
    const wchar_t* msg_verify_key_mid;
    const wchar_t* msg_verify_key_pass;
    const wchar_t* msg_verify_key_no_corrupt;
    const wchar_t* msg_verify_key_corrupt_mid;
    const wchar_t* msg_verify_key_corrupt_suffix;
    const wchar_t* msg_verify_no_checkable_keys;

    // Scan results
    const wchar_t* msg_scan_done_archives_prefix;
    const wchar_t* msg_scan_done_archives_suffix;
    const wchar_t* msg_scan_done_keys_prefix;
    const wchar_t* msg_scan_done_keys_suffix;
    const wchar_t* msg_menu_added_prefix;
    const wchar_t* msg_menu_added_suffix;

    // Group listbox formatting fragments
    const wchar_t* grp_valid_prefix;
    const wchar_t* grp_valid_suffix;
    const wchar_t* grp_restorable;
    const wchar_t* grp_insufficient;
    const wchar_t* grp_key_set_prefix;
    const wchar_t* grp_key_threshold;
    const wchar_t* grp_key_valid_prefix;
    const wchar_t* grp_key_restorable;
    const wchar_t* grp_key_insufficient;
    const wchar_t* grp_archive_id;
    const wchar_t* grp_compress;
    const wchar_t* grp_single_size;
    const wchar_t* grp_valid_shards_prefix;
    const wchar_t* grp_missing_shards;
    const wchar_t* grp_missing_shards_suffix;
    const wchar_t* grp_corrupted_skipped;
    const wchar_t* grp_meet_restore;
    const wchar_t* grp_cannot_restore;
    const wchar_t* grp_archive_fallback;
};

struct ContextMenuStrings {
    ActiveLang lang = ActiveLang::ZhCN;

    const wchar_t* menu_brand;
    const wchar_t* menu_split;
    const wchar_t* menu_restore_files;
    const wchar_t* menu_restore_key;
    const wchar_t* shard_type;
    const wchar_t* shard_open;
    const wchar_t* shard_restore;
    const wchar_t* shard_verify;
    const wchar_t* shard_restore_gui;
    const wchar_t* key_type;
    const wchar_t* key_open;
    const wchar_t* key_use;
    const wchar_t* key_open_restore_tab;
    const wchar_t* keyshard_restore_key;
    const wchar_t* keyshard_verify;
    const wchar_t* keyshard_restore_files;
};

LangMode load_lang_mode();
void save_lang_mode(LangMode mode);
ActiveLang resolve_lang(LangMode mode);
const LangStrings& get_strings(ActiveLang lang);
const ContextMenuStrings& get_context_menu_strings(ActiveLang lang);
const wchar_t* lang_to_code(ActiveLang lang);
bool parse_lang_code(const std::wstring& code, ActiveLang& out);
const wchar_t* ui_font_family_for_lang(ActiveLang lang);

} // namespace sss::gui
