#include "cli.hpp"

#include "../core/compress.hpp"
#include "../core/format.hpp"
#include "../core/pipeline.hpp"
#include "../core/shard.hpp"
#ifndef SSS_PORTABLE
#include "../shell/context_menu.hpp"
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace sss {

void print_cli_help() {
    std::wcout
        << L"SecureShardStorage (SSStorage) " << utf8_to_wide(kVersionString) << L"\n"
        << L"Usage:\n"
        << L"  SSStorage.exe                              Launch GUI\n"
        << L"  SSStorage.exe split <paths...> [options]   Pack, compress, optional encrypt, AONT & RS split\n"
        << L"  SSStorage.exe restore <shard|dir> [options] Restore & decrypt shards\n"
        << L"  SSStorage.exe verify <shard|dir>           Verify shard integrity & list groups\n"
        << L"  SSStorage.exe keygen [options]             Generate standalone .ssskey or .ssskey.* shards\n"
        << L"  SSStorage.exe key-restore <keyshard|dir>   Reconstruct standalone .ssskey from key shards\n"
#ifndef SSS_PORTABLE
        << L"  SSStorage.exe shell <install|uninstall|sync|status> [--user] [--lang <code>]  Manage context menu\n"
#endif
        << L"\n"
        << L"split options:\n"
        << L"  -o <dir>              Output directory (default: current dir)\n"
        << L"  --name <base>         Archive base filename\n"
        << L"  -k <2..255>           Minimum shards to restore (default: 3)\n"
        << L"  -n <K..255>           Total shards (default: 5)\n"
        << L"  --compress <mode>     store | xpress | mszip | lzms (default: mszip)\n"
        << L"  --enc <mode>          none | password | keyfile | keyshards (default: none)\n"
        << L"  --pass <password>     Password (for --enc password)\n"
        << L"  --key-out <path>      Output .ssskey path (for --enc keyfile)\n"
        << L"  --kk <2..255>         Key shards threshold (for --enc keyshards)\n"
        << L"  --nk <Kk..255>        Key shards total (for --enc keyshards)\n"
        << L"  --key-dir <dir>       Output dir for .ssskey.* shards\n"
        << L"  --quick               Quick 3-of-5 unencrypted split into subfolder\n"
        << L"  -y, --yes             Skip confirmation prompt when a single shard exceeds 4 GB\n\n"
        << L"restore options:\n"
        << L"  -o <dir>              Output directory (default: current dir)\n"
        << L"  --pass <password>     Password if archive is password-encrypted\n"
        << L"  --key <path.ssskey>   Key file if archive uses keyfile / restored key\n"
        << L"  --keys <k1> <k2>...   Raw key shards (.ssskey.*) for one-step restore\n";
}

namespace {

CompressMode parse_compress(const std::wstring& s) {
    if (s == L"store" || s == L"none") return CompressMode::Store;
    if (s == L"xpress" || s == L"fast") return CompressMode::XpressFast;
    if (s == L"lzms" || s == L"max") return CompressMode::LzmsMax;
    return CompressMode::MszipStd;
}

EncryptMode parse_encrypt(const std::wstring& s) {
    if (s == L"password" || s == L"pass") return EncryptMode::Password;
    if (s == L"keyfile" || s == L"key" || s == L"single") return EncryptMode::SingleKeyFile;
    if (s == L"keyshards" || s == L"sharded") return EncryptMode::ShardedKeyFile;
    return EncryptMode::None;
}

std::wstring default_base_for_path(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    if (pos != std::wstring::npos && pos + 1 < path.size()) {
        return path.substr(pos + 1);
    }
    return L"archive";
}

int run_split(int argc, wchar_t** argv) {
    SplitRequest req;
    req.k = 3;
    req.n = 5;
    req.compress_mode = CompressMode::MszipStd;
    req.encrypt_mode = EncryptMode::None;
    bool quick = false;
    bool auto_yes = false;

    for (int i = 2; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"-o" && i + 1 < argc) {
            req.output_dir = argv[++i];
        } else if (a == L"--name" && i + 1 < argc) {
            req.archive_base_name = argv[++i];
        } else if (a == L"-k" && i + 1 < argc) {
            req.k = static_cast<uint8_t>(std::stoi(argv[++i]));
        } else if (a == L"-n" && i + 1 < argc) {
            req.n = static_cast<uint8_t>(std::stoi(argv[++i]));
        } else if (a == L"--compress" && i + 1 < argc) {
            req.compress_mode = parse_compress(argv[++i]);
        } else if (a == L"--enc" && i + 1 < argc) {
            req.encrypt_mode = parse_encrypt(argv[++i]);
        } else if (a == L"--pass" && i + 1 < argc) {
            req.password_utf8 = wide_to_utf8(argv[++i]);
            req.encrypt_mode = EncryptMode::Password;
        } else if (a == L"--key-out" && i + 1 < argc) {
            req.single_key_out_path = argv[++i];
            req.encrypt_mode = EncryptMode::SingleKeyFile;
        } else if (a == L"--kk" && i + 1 < argc) {
            req.key_kk = static_cast<uint8_t>(std::stoi(argv[++i]));
            req.encrypt_mode = EncryptMode::ShardedKeyFile;
        } else if (a == L"--nk" && i + 1 < argc) {
            req.key_nk = static_cast<uint8_t>(std::stoi(argv[++i]));
            req.encrypt_mode = EncryptMode::ShardedKeyFile;
        } else if (a == L"--key-dir" && i + 1 < argc) {
            req.key_shards_dir = argv[++i];
        } else if (a == L"--quick") {
            quick = true;
        } else if (a == L"-y" || a == L"--yes") {
            auto_yes = true;
        } else if (!a.empty() && a[0] != L'-') {
            req.input_paths.push_back(a);
        }
    }

    if (req.input_paths.empty()) {
        std::wcerr << L"[ERROR] Missing input file or folder.\n";
        return 2;
    }

    if (req.archive_base_name.empty()) {
        req.archive_base_name = default_base_for_path(req.input_paths[0]);
    }

    if (req.output_dir.empty()) {
        if (quick) {
            size_t pos = req.input_paths[0].find_last_of(L"\\/");
            std::wstring parent = (pos == std::wstring::npos) ? L"." : req.input_paths[0].substr(0, pos);
            if (parent.empty()) parent = L"\\";
            req.output_dir = parent + L"\\" + req.archive_base_name + L"_SSStorage";
        } else {
            req.output_dir = L".";
        }
    }

    req.confirm_large_shards = [auto_yes](uint64_t single_shard_bytes, uint8_t rk, uint8_t rn,
                                         const std::wstring&) -> bool {
        std::wstring sz = format_size_human(single_shard_bytes);
        if (auto_yes) {
            std::wcerr << L"[WARN] Single shard size (" << sz << L", " << int(rk) << L"/" << int(rn)
                       << L") exceeds 4 GB; continuing (--yes).\n";
            return true;
        }
        HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
        DWORD mode = 0;
        if (hIn == nullptr || hIn == INVALID_HANDLE_VALUE || !GetConsoleMode(hIn, &mode)) {
            std::wcerr << L"[WARN] Single shard size (" << sz << L", " << int(rk) << L"/" << int(rn)
                       << L") exceeds 4 GB. Re-run with --yes to proceed.\n";
            return false;
        }
        std::wcerr << L"[WARN] Single shard size (" << sz << L", " << int(rk) << L"/" << int(rn)
                   << L") exceeds 4 GB.\nContinue anyway? [y/N]: " << std::flush;
        std::string line;
        if (!std::getline(std::cin, line)) return false;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        return _stricmp(line.c_str(), "y") == 0 || _stricmp(line.c_str(), "yes") == 0;
    };

    SplitResult res;
    Status st = split_archive(req, res);
    if (!st) {
        if (st.code == StatusCode::Cancelled) {
            std::wcerr << L"[CANCELLED] " << utf8_to_wide(st.message) << L"\n";
            return 3;
        }
        std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
        return 1;
    }

    std::wcout << L"Split complete: " << req.k << L"-of-" << req.n << L" shards written to "
               << req.output_dir << L"\n";
    std::wcout << L"  Compressed: " << format_size_human(res.orig_tar_size) << L" -> "
               << format_size_human(res.compressed_size) << L"\n";
    std::wcout << L"  Per shard:  " << format_size_human(res.shard_size_each) << L"\n";
    if (!res.single_key_file.empty()) {
        std::wcout << L"  Key file:   " << res.single_key_file << L"\n";
    }
    if (!res.key_shard_files.empty()) {
        std::wcout << L"  Key shards: " << res.key_shard_files.size() << L" files written\n";
    }
    return 0;
}

int run_restore(int argc, wchar_t** argv) {
    RestoreRequest req;
    std::wstring seed;
    bool collecting_keys = false;

    for (int i = 2; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"-o" && i + 1 < argc) {
            collecting_keys = false;
            req.output_dir = argv[++i];
        } else if (a == L"--pass" && i + 1 < argc) {
            collecting_keys = false;
            req.password_utf8 = wide_to_utf8(argv[++i]);
        } else if (a == L"--key" && i + 1 < argc) {
            collecting_keys = false;
            req.key_file_path = argv[++i];
        } else if (a == L"--keys") {
            collecting_keys = true;
        } else if (!a.empty() && a[0] != L'-') {
            if (collecting_keys) {
                req.key_shard_paths.push_back(a);
            } else {
                seed = a;
            }
        }
    }

    if (seed.empty()) {
        std::wcerr << L"[ERROR] Missing shard file or directory path.\n";
        return 2;
    }
    if (req.output_dir.empty()) {
        req.output_dir = L".";
    }

    // Auto-discover sibling shards
    std::vector<DiscoveredArchiveGroup> groups;
    Status st = discover_shards_in_path(seed, groups);
    if (!st) {
        std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
        return 1;
    }
    if (groups.empty()) {
        std::wcerr << L"[ERROR] No valid .sss shard archive found in directory.\n";
        return 1;
    }

    // Pick first restorable group (groups[0] is already prioritized)
    req.shard_paths.clear();
    for (const auto& e : groups[0].entries) {
        if (e.checksum_ok) req.shard_paths.push_back(e.path);
    }

    RestoreResult res;
    st = restore_archive(req, res);
    if (!st) {
        std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
        return 1;
    }

    std::wcout << L"Restore complete: " << res.restored_name << L"\n";
    std::wcout << L"  Shards used: " << res.used_shard_indices.size() << L"/" << res.n_total
               << L" (threshold " << res.k_used << L")\n";
    if (!res.skipped_corrupted_indices.empty()) {
        std::wcout << L"  Skipped corrupted shards: " << res.skipped_corrupted_indices.size() << L"\n";
    }
    return 0;
}

int run_verify(int argc, wchar_t** argv) {
    if (argc < 3) {
        std::wcerr << L"[ERROR] Missing shard file or directory path.\n";
        return 2;
    }
    std::vector<DiscoveredArchiveGroup> groups;
    Status st = discover_shards_in_path(argv[2], groups);
    if (!st) {
        std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
        return 1;
    }

    std::wcout << L"Found " << groups.size() << L" archive shard group(s):\n";
    for (size_t i = 0; i < groups.size(); ++i) {
        const auto& g = groups[i];
        std::wcout << L"\n[" << (i + 1) << L"] " << utf8_to_wide(g.archive_name_utf8)
                   << L" (ID: " << format_uuid_short(g.archive_id) << L")\n"
                   << L"  Scheme:    " << int(g.k_threshold) << L"-of-" << int(g.n_total) << L"\n"
                   << L"  Compress:  " << compress_mode_label(g.compress_mode) << L"\n"
                   << L"  Encrypt:   " << encrypt_mode_label(g.encrypt_mode) << L"\n"
                   << L"  Valid:     " << g.valid_indices.size() << L"/" << int(g.n_total)
                   << L" (" << (g.can_restore() ? L"READY TO RESTORE" : L"INSUFFICIENT SHARDS") << L")\n";
        if (!g.corrupted_indices.empty()) {
            std::wcout << L"  Corrupted: " << g.corrupted_indices.size() << L" shard(s)\n";
        }
        if (!g.missing_indices.empty()) {
            std::wcout << L"  Missing:   " << g.missing_indices.size() << L" shard(s)\n";
        }
    }
    return 0;
}

int run_keygen(int argc, wchar_t** argv) {
    std::wstring out_single;
    std::wstring shards_dir = L".";
    std::wstring label = L"key";
    bool sharded = false;
    uint8_t kk = 2;
    uint8_t nk = 3;

    for (int i = 2; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"-o" && i + 1 < argc) {
            out_single = argv[++i];
        } else if (a == L"--label" && i + 1 < argc) {
            label = argv[++i];
        } else if (a == L"--shards-dir" && i + 1 < argc) {
            shards_dir = argv[++i];
            sharded = true;
        } else if (a == L"--kk" && i + 1 < argc) {
            kk = static_cast<uint8_t>(std::stoi(argv[++i]));
            sharded = true;
        } else if (a == L"--nk" && i + 1 < argc) {
            nk = static_cast<uint8_t>(std::stoi(argv[++i]));
            sharded = true;
        }
    }

    AesKey256 key{};
    Uuid128 key_set_id{};
    generate_key_material(key, key_set_id);
    std::string label_u8 = wide_to_utf8(label);

    if (!sharded) {
        if (out_single.empty()) out_single = L"master.ssskey";
        SingleKeyFile kf;
        kf.key_set_id = key_set_id;
        kf.key = key;
        kf.label_utf8 = label_u8;
        Status st = write_single_key_file(out_single, kf);
        secure_zero(key.data(), key.size());
        if (!st) {
            std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
            return 1;
        }
        std::wcout << L"Generated key file: " << out_single << L"\n";
        return 0;
    }

    std::vector<ShamirKeyShare> shares;
    Status st = shamir_split_key(key, kk, nk, shares);
    secure_zero(key.data(), key.size());
    if (!st) {
        std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
        return 1;
    }

    for (const auto& sh : shares) {
        KeyShardFile ksf;
        ksf.kk_threshold = kk;
        ksf.nk_total = nk;
        ksf.share_x = sh.x;
        ksf.key_set_id = key_set_id;
        ksf.y_share = sh.y;
        ksf.label_utf8 = label_u8;
        std::wstring out_p = shards_dir + L"\\" + make_key_shard_filename(label, sh.x);
        st = write_key_shard_file(out_p, ksf);
        secure_zero(ksf.y_share.data(), ksf.y_share.size());
        if (!st) {
            std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
            return 1;
        }
        std::wcout << L"  Wrote key shard: " << out_p << L"\n";
    }
    return 0;
}

int run_key_restore(int argc, wchar_t** argv) {
    if (argc < 3) {
        std::wcerr << L"[ERROR] Missing key shard file or directory path.\n";
        return 2;
    }

    std::wstring seed;
    std::vector<std::wstring> explicit_shards;
    std::wstring out_path;

    for (int i = 2; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"-o" && i + 1 < argc) {
            out_path = argv[++i];
        } else {
            std::error_code ec;
            if (fs::is_regular_file(fs::path(a), ec)) {
                // Check if .ssskey.* shard (ends with .NNN) vs directory
                explicit_shards.push_back(a);
            } else {
                seed = a;
            }
        }
    }

    if (!seed.empty()) {
        std::vector<DiscoveredKeyGroup> kgroups;
        Status st = discover_key_shards_in_path(seed, kgroups);
        if (!st || kgroups.empty()) {
            std::wcerr << L"[ERROR] " << utf8_to_wide(st.ok() ? "No key shards found" : st.message) << L"\n";
            return 1;
        }
        explicit_shards = kgroups[0].valid_paths;
        if (out_path.empty()) {
            std::wstring lbl = utf8_to_wide(kgroups[0].label_utf8);
            if (lbl.empty()) lbl = L"restored_key";
            out_path = fs::path(seed).wstring() + L"\\" + lbl + L".ssskey";
        }
    }

    if (explicit_shards.empty()) {
        std::wcerr << L"[ERROR] No .ssskey.* shards found.\n";
        return 1;
    }
    if (out_path.empty()) out_path = L"restored.ssskey";

    KeyRestoreRequest req;
    req.key_shard_paths = explicit_shards;
    req.output_key_path = out_path;

    KeyRestoreResult res;
    Status st = restore_key_shards(req, res);
    if (!st) {
        std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
        return 1;
    }

    std::wcout << L"Key restored (" << int(res.kk_used) << L"-of-" << int(res.nk_total)
               << L") -> " << res.output_key_path << L"\n";
    return 0;
}

#ifndef SSS_PORTABLE
int run_shell(int argc, wchar_t** argv) {
    if (argc < 3) {
        std::wcerr << L"[ERROR] Usage: SSStorage.exe shell <install|uninstall|sync|status> [--user] [--lang <code>]\n";
        return 2;
    }
    std::wstring sub = argv[2];
    if (sub == L"status") {
        std::wstring lang = get_installed_context_menu_lang();
        std::wcout << L"HKLM Context Menu: " << (is_context_menu_installed_hklm() ? L"INSTALLED" : L"NOT INSTALLED") << L"\n";
        std::wcout << L"HKCU Context Menu: " << (is_context_menu_installed_hkcu() ? L"INSTALLED" : L"NOT INSTALLED") << L"\n";
        std::wcout << L"Synced Language  : " << (lang.empty() ? L"(default)" : lang) << L"\n";
        return 0;
    }

    bool user_only = false;
    gui::ActiveLang lang = gui::resolve_lang(gui::load_lang_mode());
    for (int i = 3; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--user" || a == L"-u") {
            user_only = true;
        } else if (a == L"--lang" && i + 1 < argc) {
            if (!gui::parse_lang_code(argv[++i], lang)) {
                std::wcerr << L"[ERROR] Unknown language code: " << argv[i] << L"\n";
                return 2;
            }
        } else {
            std::wcerr << L"[ERROR] Unknown option: " << a << L"\n";
            return 2;
        }
    }

    std::wstring exe = get_module_exe_path();
    if (sub == L"sync") {
        Status st = install_context_menu_hkcu(exe, lang, !is_context_menu_installed_hklm());
        if (!st) {
            std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
            return 1;
        }
        std::wcout << L"HKCU context menu synced (" << gui::lang_to_code(lang) << L") successfully.\n";
        return 0;
    }

    bool install = (sub == L"install");
    if (!install && sub != L"uninstall") {
        std::wcerr << L"[ERROR] Unknown shell subcommand: " << sub << L"\n";
        return 2;
    }

    Status st;
    if (user_only) {
        st = install ? install_context_menu_hkcu(exe, lang, true)
                     : uninstall_context_menu_hkcu();
    } else {
        if (install) {
            st = install_context_menu_hklm(exe, lang);
            if (st && is_same_user_as_shell_user()) {
                install_context_menu_hkcu(exe, lang, false);
            }
        } else {
            st = uninstall_context_menu_hklm();
            if (st && is_same_user_as_shell_user()) {
                uninstall_context_menu_hkcu();
            }
        }
    }
    if (!st) {
        std::wcerr << L"[ERROR] " << utf8_to_wide(st.message) << L"\n";
        return 1;
    }
    std::wcout << (user_only ? L"HKCU" : L"HKLM+HKCU") << L" context menu "
               << (install ? L"installed" : L"uninstalled") << L" successfully ("
               << gui::lang_to_code(lang) << L").\n";
    return 0;
}
#endif

} // namespace

int try_run_cli(int argc, wchar_t** argv) {
    if (argc < 2 || !argv || !argv[1]) return -1;
    std::wstring cmd = argv[1];

    if (cmd == L"split") return run_split(argc, argv);
    if (cmd == L"restore") return run_restore(argc, argv);
    if (cmd == L"verify") return run_verify(argc, argv);
    if (cmd == L"keygen") return run_keygen(argc, argv);
    if (cmd == L"key-restore") return run_key_restore(argc, argv);
#ifndef SSS_PORTABLE
    if (cmd == L"shell") return run_shell(argc, argv);
#endif
    if (cmd == L"help" || cmd == L"--help" || cmd == L"-h" || cmd == L"/?") {
        print_cli_help();
        return 0;
    }
    return -1;
}

} // namespace sss
