#pragma once

#include "../gui/i18n.hpp"

namespace sss::setup {

struct SetupStrings {
    gui::ActiveLang lang = gui::ActiveLang::ZhCN;

    // Main installer window
    const wchar_t* window_title;
    const wchar_t* header_title;
    const wchar_t* subtitle_prefix;
    const wchar_t* subtitle_arch64_suffix;
    const wchar_t* subtitle_arch32_suffix;
    const wchar_t* lbl_install_dir;
    const wchar_t* btn_browse;
    const wchar_t* dlg_browse_title;
    const wchar_t* lbl_options;
    const wchar_t* chk_shell;
    const wchar_t* chk_start_menu;
    const wchar_t* chk_desktop;
    const wchar_t* chk_launch;
    const wchar_t* status_ready;
    const wchar_t* btn_install;
    const wchar_t* btn_cancel;

    // Prompt dialogs
    const wchar_t* prompt_title;
    const wchar_t* prompt_ok;
    const wchar_t* prompt_exit_setup;
    const wchar_t* prompt_close_and_install;
    const wchar_t* err_empty_dir;
    const wchar_t* msg_same_version;
    const wchar_t* msg_newer_version;
    const wchar_t* msg_running_confirm;
    const wchar_t* status_extracting_prefix;
    const wchar_t* status_extracting_suffix;
    const wchar_t* status_registering;
    const wchar_t* status_context_menu;
    const wchar_t* status_done;
    const wchar_t* status_failed;
    const wchar_t* err_install_title;
    const wchar_t* err_install_body;

    // Shortcut descriptions / names
    const wchar_t* shortcut_desc_app;
    const wchar_t* shortcut_desc_uninstall;
    const wchar_t* uninstall_lnk_name;

    // Uninstaller dialogs
    const wchar_t* uninstall_title;
    const wchar_t* uninstall_confirm_body;
    const wchar_t* uninstall_done_title;
    const wchar_t* uninstall_done_body;
};

namespace detail {

inline constexpr SetupStrings kSetupZhCN = {
    gui::ActiveLang::ZhCN,
    L"SSStorage 安装程序",
    L"安装 SSStorage",
    L"SecureShardStorage ",
    L" · 64-bit 安装包",
    L" · 32-bit 安装包",
    L"安装目录",
    L"浏览...",
    L"选择 SSStorage 自定义安装目录",
    L"附加选项",
    L"添加到 Windows 右键菜单 (随界面语言自动同步)",
    L"创建开始菜单快捷方式",
    L"创建桌面快捷方式",
    L"安装完成后立即启动 SSStorage",
    L"准备就绪。点击「立即安装」开始。",
    L"立即安装",
    L"取消",

    L"提示",
    L"确定",
    L"退出安装程序",
    L"关闭并安装",
    L"请指定有效的安装目录。",
    L"已安装此版本，即将退出安装程序。",
    L"已安装更高版本，即将退出安装程序。",
    L"SecureShardStorage 正在运行，是否关闭并安装？",
    L"正在释放程序文件到 ",
    L" ...",
    L"正在注册卸载信息与快捷方式...",
    L"正在注册 Windows 右键菜单...",
    L"安装完成！",
    L"安装失败，请检查目录权限。",
    L"安装失败",
    L"安装失败，请确保您具有管理员权限且目录可写。",

    L"SSStorage - 分片压缩与加密存储工具",
    L"卸载 SecureShardStorage",
    L"卸载 SSStorage.lnk",

    L"卸载 SSStorage",
    L"确定要从计算机上卸载 SecureShardStorage (SSStorage) 吗？\n\n卸载将移除安装目录中的程序文件、右键菜单以及快捷方式（不会删除您已有的 .sss / .ssskey 数据文件）。",
    L"卸载完成",
    L"SecureShardStorage (SSStorage) 已成功卸载。",
};

inline constexpr SetupStrings kSetupZhTW = {
    gui::ActiveLang::ZhTW,
    L"SSStorage 安裝程式",
    L"安裝 SSStorage",
    L"SecureShardStorage ",
    L" · 64-bit 安裝程式",
    L" · 32-bit 安裝程式",
    L"安裝目錄",
    L"瀏覽...",
    L"選擇 SSStorage 自訂安裝目錄",
    L"附加選項",
    L"新增至 Windows 右鍵選單 (隨介面語言自動同步)",
    L"建立開始功能表捷徑",
    L"建立桌面捷徑",
    L"安裝完成後立即啟動 SSStorage",
    L"準備就緒。點擊「立即安裝」開始。",
    L"立即安裝",
    L"取消",

    L"提示",
    L"確定",
    L"結束安裝程式",
    L"關閉並安裝",
    L"請指定有效的安裝目錄。",
    L"已安裝此版本，即將結束安裝程式。",
    L"已安裝更高版本，即將結束安裝程式。",
    L"SecureShardStorage 正在執行，是否關閉並安裝？",
    L"正在釋放程式檔案至 ",
    L" ...",
    L"正在註冊解除安裝資訊與捷徑...",
    L"正在註冊 Windows 右鍵選單...",
    L"安裝完成！",
    L"安裝失敗，請檢查目錄權限。",
    L"安裝失敗",
    L"安裝失敗，請確認您具備系統管理員權限且目錄可寫入。",

    L"SSStorage - 分片壓縮與加密儲存工具",
    L"解除安裝 SecureShardStorage",
    L"解除安裝 SSStorage.lnk",

    L"解除安裝 SSStorage",
    L"確定要從電腦上解除安裝 SecureShardStorage (SSStorage) 嗎？\n\n解除安裝將移除安裝目錄中的程式檔案、右鍵選單以及捷徑（不會刪除您既有的 .sss / .ssskey 資料檔案）。",
    L"解除安裝完成",
    L"SecureShardStorage (SSStorage) 已成功解除安裝。",
};

inline constexpr SetupStrings kSetupEnUS = {
    gui::ActiveLang::EnUS,
    L"SSStorage Setup",
    L"Install SSStorage",
    L"SecureShardStorage ",
    L" · 64-bit Installer",
    L" · 32-bit Installer",
    L"Install Folder",
    L"Browse...",
    L"Choose Custom Install Folder for SSStorage",
    L"Additional Options",
    L"Add to Windows context menu (syncs with app language)",
    L"Create Start Menu shortcut",
    L"Create Desktop shortcut",
    L"Launch SSStorage after installation",
    L"Ready. Click \"Install Now\" to begin.",
    L"Install Now",
    L"Cancel",

    L"Notice",
    L"OK",
    L"Exit Setup",
    L"Close & Install",
    L"Please specify a valid installation folder.",
    L"This version is already installed. Setup will now exit.",
    L"A newer version is already installed. Setup will now exit.",
    L"SecureShardStorage is currently running. Close it and continue installing?",
    L"Extracting files to ",
    L"...",
    L"Registering uninstaller and shortcuts...",
    L"Registering Windows context menu...",
    L"Installation complete!",
    L"Installation failed. Please check folder permissions.",
    L"Installation Failed",
    L"Installation failed. Make sure you have administrator privileges and the folder is writable.",

    L"SSStorage - File Sharding & Encrypted Storage Tool",
    L"Uninstall SecureShardStorage",
    L"Uninstall SSStorage.lnk",

    L"Uninstall SSStorage",
    L"Are you sure you want to uninstall SecureShardStorage (SSStorage)?\n\nThis will remove program files, context menu entries, and shortcuts (your existing .sss / .ssskey data files will not be deleted).",
    L"Uninstall Complete",
    L"SecureShardStorage (SSStorage) has been successfully uninstalled.",
};

inline constexpr SetupStrings kSetupRuRU = {
    gui::ActiveLang::RuRU,
    L"Установка SSStorage",
    L"Установка SSStorage",
    L"SecureShardStorage ",
    L" · Установщик 64-бит",
    L" · Установщик 32-бит",
    L"Папка установки",
    L"Обзор...",
    L"Выберите папку установки SSStorage",
    L"Дополнительные параметры",
    L"Добавить в контекстное меню Windows (синхр. с языком)",
    L"Создать ярлык в меню «Пуск»",
    L"Создать ярлык на рабочем столе",
    L"Запустить SSStorage после установки",
    L"Готово. Нажмите «Установить».",
    L"Установить",
    L"Отмена",

    L"Внимание",
    L"OK",
    L"Выйти",
    L"Закрыть и установить",
    L"Укажите действительную папку установки.",
    L"Эта версия уже установлена. Установщик будет закрыт.",
    L"Установлена более новая версия. Установщик будет закрыт.",
    L"SecureShardStorage уже запущен. Закрыть его и продолжить установку?",
    L"Копирование файлов в ",
    L"...",
    L"Регистрация деинсталлятора и ярлыков...",
    L"Регистрация контекстного меню Windows...",
    L"Установка завершена!",
    L"Ошибка установки. Проверьте права доступа к папке.",
    L"Ошибка установки",
    L"Установка не выполнена. Убедитесь, что у вас есть права администратора и папка доступна для записи.",

    L"SSStorage — разделение файлов и шифрованное хранение",
    L"Удалить SecureShardStorage",
    L"Удалить SSStorage.lnk",

    L"Удаление SSStorage",
    L"Удалить SecureShardStorage (SSStorage) с компьютера?\n\nБудут удалены файлы программы, пункты контекстного меню и ярлыки (ваши файлы данных .sss / .ssskey затронуты не будут).",
    L"Удаление завершено",
    L"SecureShardStorage (SSStorage) успешно удалён.",
};

inline constexpr SetupStrings kSetupEsES = {
    gui::ActiveLang::EsES,
    L"Instalación de SSStorage",
    L"Instalar SSStorage",
    L"SecureShardStorage ",
    L" · Instalador 64 bits",
    L" · Instalador 32 bits",
    L"Carpeta de instalación",
    L"Examinar...",
    L"Elegir carpeta de instalación de SSStorage",
    L"Opciones adicionales",
    L"Añadir al menú contextual de Windows (sincronizado)",
    L"Crear acceso directo en el menú Inicio",
    L"Crear acceso directo en el escritorio",
    L"Iniciar SSStorage al finalizar",
    L"Listo. Haga clic en \"Instalar ahora\".",
    L"Instalar ahora",
    L"Cancelar",

    L"Aviso",
    L"Aceptar",
    L"Salir",
    L"Cerrar e instalar",
    L"Especifique una carpeta de instalación válida.",
    L"Esta versión ya está instalada. El instalador se cerrará.",
    L"Ya hay instalada una versión más reciente. El instalador se cerrará.",
    L"SecureShardStorage se está ejecutando. ¿Cerrarlo y continuar con la instalación?",
    L"Extrayendo archivos en ",
    L"...",
    L"Registrando desinstalador y accesos directos...",
    L"Registrando menú contextual de Windows...",
    L"¡Instalación completada!",
    L"Error de instalación. Compruebe los permisos de la carpeta.",
    L"Error de instalación",
    L"Error de instalación. Asegúrese de tener privilegios de administrador y de que la carpeta sea escribible.",

    L"SSStorage - Fragmentación y almacenamiento cifrado",
    L"Desinstalar SecureShardStorage",
    L"Desinstalar SSStorage.lnk",

    L"Desinstalar SSStorage",
    L"¿Desea desinstalar SecureShardStorage (SSStorage) del equipo?\n\nSe eliminarán los archivos del programa, el menú contextual y los accesos directos (sus archivos de datos .sss / .ssskey no se borrarán).",
    L"Desinstalación completada",
    L"SecureShardStorage (SSStorage) se ha desinstalado correctamente.",
};

inline constexpr SetupStrings kSetupPtBR = {
    gui::ActiveLang::PtBR,
    L"Instalação do SSStorage",
    L"Instalar SSStorage",
    L"SecureShardStorage ",
    L" · Instalador 64 bits",
    L" · Instalador 32 bits",
    L"Pasta de instalação",
    L"Procurar...",
    L"Escolher pasta de instalação do SSStorage",
    L"Opções adicionais",
    L"Adicionar ao menu de contexto do Windows (sincronizado)",
    L"Criar atalho no Menu Iniciar",
    L"Criar atalho na Área de Trabalho",
    L"Iniciar o SSStorage ao concluir",
    L"Pronto. Clique em \"Instalar agora\".",
    L"Instalar agora",
    L"Cancelar",

    L"Aviso",
    L"OK",
    L"Sair",
    L"Fechar e instalar",
    L"Especifique uma pasta de instalação válida.",
    L"Esta versão já está instalada. O instalador será encerrado.",
    L"Uma versão mais recente já está instalada. O instalador será encerrado.",
    L"O SecureShardStorage está em execução. Deseja fechar e continuar a instalação?",
    L"Extraindo arquivos para ",
    L"...",
    L"Registrando desinstalador e atalhos...",
    L"Registrando menu de contexto do Windows...",
    L"Instalação concluída!",
    L"Falha na instalação. Verifique as permissões da pasta.",
    L"Falha na instalação",
    L"Falha na instalação. Verifique se você tem privilégios de administrador e se a pasta permite gravação.",

    L"SSStorage - Fragmentação e armazenamento criptografado",
    L"Desinstalar SecureShardStorage",
    L"Desinstalar SSStorage.lnk",

    L"Desinstalar o SSStorage",
    L"Deseja desinstalar o SecureShardStorage (SSStorage) do computador?\n\nIsso removerá os arquivos do programa, o menu de contexto e os atalhos (seus arquivos de dados .sss / .ssskey não serão excluídos).",
    L"Desinstalação concluída",
    L"O SecureShardStorage (SSStorage) foi desinstalado com sucesso.",
};

inline constexpr SetupStrings kSetupFrFR = {
    gui::ActiveLang::FrFR,
    L"Installation de SSStorage",
    L"Installer SSStorage",
    L"SecureShardStorage ",
    L" · Installateur 64 bits",
    L" · Installateur 32 bits",
    L"Dossier d'installation",
    L"Parcourir...",
    L"Choisir le dossier d'installation de SSStorage",
    L"Options supplémentaires",
    L"Ajouter au menu contextuel Windows (sync. avec la langue)",
    L"Créer un raccourci dans le menu Démarrer",
    L"Créer un raccourci sur le Bureau",
    L"Lancer SSStorage après l'installation",
    L"Prêt. Cliquez sur \"Installer\".",
    L"Installer",
    L"Annuler",

    L"Information",
    L"OK",
    L"Quitter",
    L"Fermer et installer",
    L"Veuillez indiquer un dossier d'installation valide.",
    L"Cette version est déjà installée. Le programme d'installation va quitter.",
    L"Une version plus récente est déjà installée. Le programme d'installation va quitter.",
    L"SecureShardStorage est en cours d'exécution. Fermer le programme et continuer l'installation ?",
    L"Extraction des fichiers vers ",
    L"...",
    L"Enregistrement du désinstallateur et des raccourcis...",
    L"Enregistrement du menu contextuel Windows...",
    L"Installation terminée !",
    L"Échec de l'installation. Vérifiez les permissions du dossier.",
    L"Échec de l'installation",
    L"Échec de l'installation. Vérifiez que vous disposez des droits d'administrateur et que le dossier est accessible en écriture.",

    L"SSStorage - Fractionnement et stockage chiffré",
    L"Désinstaller SecureShardStorage",
    L"Désinstaller SSStorage.lnk",

    L"Désinstaller SSStorage",
    L"Voulez-vous désinstaller SecureShardStorage (SSStorage) de cet ordinateur ?\n\nLes fichiers du programme, le menu contextuel et les raccourcis seront supprimés (vos fichiers de données .sss / .ssskey existants ne seront pas effacés).",
    L"Désinstallation terminée",
    L"SecureShardStorage (SSStorage) a été désinstallé avec succès.",
};

inline constexpr SetupStrings kSetupDeDE = {
    gui::ActiveLang::DeDE,
    L"SSStorage-Installation",
    L"SSStorage installieren",
    L"SecureShardStorage ",
    L" · 64-Bit-Installer",
    L" · 32-Bit-Installer",
    L"Installationsordner",
    L"Durchsuchen...",
    L"SSStorage-Installationsordner auswählen",
    L"Zusätzliche Optionen",
    L"Zum Windows-Kontextmenü hinzufügen (sprachsynchron)",
    L"Startmenü-Verknüpfung erstellen",
    L"Desktop-Verknüpfung erstellen",
    L"SSStorage nach der Installation starten",
    L"Bereit. Klicken Sie auf \"Installieren\".",
    L"Installieren",
    L"Abbrechen",

    L"Hinweis",
    L"OK",
    L"Beenden",
    L"Schließen & installieren",
    L"Bitte geben Sie einen gültigen Installationsordner an.",
    L"Diese Version ist bereits installiert. Das Installationsprogramm wird beendet.",
    L"Eine neuere Version ist bereits installiert. Das Installationsprogramm wird beendet.",
    L"SecureShardStorage wird derzeit ausgeführt. Schließen und Installation fortsetzen?",
    L"Dateien werden entpackt nach ",
    L"...",
    L"Deinstallationseintrag und Verknüpfungen erstellen...",
    L"Windows-Kontextmenü wird registriert...",
    L"Installation abgeschlossen!",
    L"Installation fehlgeschlagen. Bitte Ordnerrechte prüfen.",
    L"Installation fehlgeschlagen",
    L"Installation fehlgeschlagen. Stellen Sie sicher, dass Administratorrechte vorliegen und der Ordner beschreibbar ist.",

    L"SSStorage - Dateiaufteilung & verschlüsselter Speicher",
    L"SecureShardStorage deinstallieren",
    L"SSStorage deinstallieren.lnk",

    L"SSStorage deinstallieren",
    L"Möchten Sie SecureShardStorage (SSStorage) vom Computer deinstallieren?\n\nProgrammdateien, Kontextmenü-Einträge und Verknüpfungen werden entfernt (Ihre vorhandenen .sss- / .ssskey-Datendateien bleiben erhalten).",
    L"Deinstallation abgeschlossen",
    L"SecureShardStorage (SSStorage) wurde erfolgreich deinstalliert.",
};

inline constexpr SetupStrings kSetupJaJP = {
    gui::ActiveLang::JaJP,
    L"SSStorage インストーラー",
    L"SSStorage のインストール",
    L"SecureShardStorage ",
    L" · 64-bit インストーラー",
    L" · 32-bit インストーラー",
    L"インストール先",
    L"参照...",
    L"SSStorage のインストール先フォルダーを選択",
    L"オプション",
    L"Windows 右クリックメニューに追加（表示言語に自動同期）",
    L"スタートメニューにショートカットを作成",
    L"デスクトップにショートカットを作成",
    L"インストール完了後に SSStorage を起動",
    L"準備完了。「今すぐインストール」をクリックして開始します。",
    L"今すぐインストール",
    L"キャンセル",

    L"確認",
    L"OK",
    L"終了",
    L"閉じてインストール",
    L"有効なインストール先を指定してください。",
    L"このバージョンは既にインストールされています。インストーラーを終了します。",
    L"より新しいバージョンが既にインストールされています。インストーラーを終了します。",
    L"SecureShardStorage が実行中です。閉じてインストールを続行しますか？",
    L"ファイルを展開中：",
    L" ...",
    L"アンインストール情報とショートカットを登録中...",
    L"Windows 右クリックメニューを登録中...",
    L"インストールが完了しました！",
    L"インストールに失敗しました。フォルダーの権限を確認してください。",
    L"インストール失敗",
    L"インストールに失敗しました。管理者権限があり、書き込み可能なフォルダーか確認してください。",

    L"SSStorage - ファイル分割・暗号化ストレージツール",
    L"SecureShardStorage をアンインストール",
    L"SSStorage のアンインストール.lnk",

    L"SSStorage のアンインストール",
    L"コンピューターから SecureShardStorage (SSStorage) をアンインストールしますか？\n\nプログラムファイル、右クリックメニュー、ショートカットを削除します（既存の .sss / .ssskey データファイルは削除されません）。",
    L"アンインストール完了",
    L"SecureShardStorage (SSStorage) のアンインストールが完了しました。",
};

inline constexpr SetupStrings kSetupKoKR = {
    gui::ActiveLang::KoKR,
    L"SSStorage 설치",
    L"SSStorage 설치",
    L"SecureShardStorage ",
    L" · 64비트 설치 프로그램",
    L" · 32비트 설치 프로그램",
    L"설치 폴더",
    L"찾아보기...",
    L"SSStorage 사용자 지정 설치 폴더 선택",
    L"추가 옵션",
    L"Windows 우클릭 메뉴에 추가 (인터페이스 언어 자동 동기화)",
    L"시작 메뉴 바로 가기 만들기",
    L"바탕 화면 바로 가기 만들기",
    L"설치 완료 후 SSStorage 실행",
    L"준비되었습니다. '지금 설치'를 클릭하여 시작하세요.",
    L"지금 설치",
    L"취소",

    L"알림",
    L"확인",
    L"설치 종료",
    L"닫고 설치",
    L"유효한 설치 폴더를 지정하세요.",
    L"이미 동일한 버전이 설치되어 있습니다. 설치 프로그램을 종료합니다.",
    L"더 높은 버전이 이미 설치되어 있습니다. 설치 프로그램을 종료합니다.",
    L"SecureShardStorage가 실행 중입니다. 닫고 설치를 계속하시겠습니까?",
    L"파일 풀기 중: ",
    L" ...",
    L"제거 정보 및 바로 가기 등록 중...",
    L"Windows 우클릭 메뉴 등록 중...",
    L"설치가 완료되었습니다!",
    L"설치에 실패했습니다. 폴더 권한을 확인하세요.",
    L"설치 실패",
    L"설치에 실패했습니다. 관리자 권한이 있고 폴더에 쓸 수 있는지 확인하세요.",

    L"SSStorage - 파일 분할 및 암호화 저장 도구",
    L"SecureShardStorage 제거",
    L"SSStorage 제거.lnk",

    L"SSStorage 제거",
    L"컴퓨터에서 SecureShardStorage (SSStorage)을(를) 제거하시겠습니까?\n\n설치 폴더의 프로그램 파일, 우클릭 메뉴 및 바로 가기가 제거됩니다(기존 .sss / .ssskey 데이터 파일은 삭제되지 않습니다).",
    L"제거 완료",
    L"SecureShardStorage (SSStorage)이(가) 성공적으로 제거되었습니다.",
};

} // namespace detail

inline const SetupStrings& get_setup_strings(gui::ActiveLang lang) {
    switch (lang) {
        case gui::ActiveLang::ZhCN: return detail::kSetupZhCN;
        case gui::ActiveLang::ZhTW: return detail::kSetupZhTW;
        case gui::ActiveLang::EnUS: return detail::kSetupEnUS;
        case gui::ActiveLang::RuRU: return detail::kSetupRuRU;
        case gui::ActiveLang::EsES: return detail::kSetupEsES;
        case gui::ActiveLang::PtBR: return detail::kSetupPtBR;
        case gui::ActiveLang::FrFR: return detail::kSetupFrFR;
        case gui::ActiveLang::DeDE: return detail::kSetupDeDE;
        case gui::ActiveLang::JaJP: return detail::kSetupJaJP;
        case gui::ActiveLang::KoKR: return detail::kSetupKoKR;
    }
    return detail::kSetupEnUS;
}

} // namespace sss::setup
