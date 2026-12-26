#include "../include/Localization.h"
#include "../include/Common.h"
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dlfcn.h>

static constexpr int LANG_COUNT = (int)AppLanguage::COUNT;
static AppLanguage s_currentLanguage = AppLanguage::English;

static const char* s_langCodes[LANG_COUNT] = {
    "DE", "EN", "ES", "FR", "IT", "PT", "VI", "BE",
    "RU", "UK", "UR", "AR", "HI", "BN", "JA", "ZH"
};

static const char* s_translations[LANG_COUNT][STR_COUNT] = {
    // 0: Deutsch
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "ONLINE", "OFFLINE", "ABGESCHLOSSEN", "HERUNTERLADEN", "INSTALLATION",
        "WARTESCHLANGE", "VORBEREITUNG", "FEHLER",
        "ID", "KAT", "SYMBOL", "TITEL", "TITLE ID", "GRÖSSE", "STATUS", "FORTSCHRITT",
        "SPIEL", "UPDATE", "DLC", "DESIGN",
        "Aufgabe verwalten", "Aufgabe löschen / abbrechen", "Zurück (Kreis)",
        "X - auswählen", "Beliebige Taste zum Schließen", "△ Sprache ändern",
        "Kein Symbol verfügbar", "Aufgabe angehalten", "Aufgabe aus Liste entfernt",
        "Kein Hintergrund", "System bereit", "Warte auf Pakete...", "Deutsch",
        "Speicher", "frei von", "Nicht genügend freier Speicherplatz!", "Wenig Speicher",
        "Modell", "UDP Suche: 12814",
        "L2/R2 - Tabs  |  L1/R1 - Seite  |  X - Aktion  |  □ - Cover/Aktualisieren  |  △ - Sprache",
        "Warteschlange", "USB PKGs", "PC-Katalog",
        "Pause / Fortsetzen", "Stoppen", "Entfernen", "Fertige leeren", "Installieren",
        "APU Temp", "Keine USB PKGs gefunden", "SENDER am PC verbinden",
        "PAUSIERT", "GESTOPPT", "X - INSTALLIEREN", "X - WARTESCHLANGE",
        "AUF USB", "AUF PC", "Lade PC-Katalog...", "Wird geladen...", "Durchsuche USB...",
        "FW", "KB", "MB", "GB", "Fehler"
    },
    // 1: English
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "ONLINE", "OFFLINE", "COMPLETED", "DOWNLOADING", "INSTALLING",
        "PENDING", "PREPARING", "ERROR",
        "ID", "CAT", "ICON", "TITLE", "TITLE ID", "SIZE", "STATUS", "PROGRESS",
        "GAME", "UPDATE", "DLC", "THEME",
        "Manage task", "Delete / cancel task", "Back (Circle)",
        "X - select", "Press any button to close", "△ Change language",
        "No icon available", "Task stopped", "Task removed from list",
        "No BG", "System ready", "Waiting for packages...", "English",
        "Storage", "free of", "Not enough free disk space!", "Low space",
        "Model", "UDP beacon: 12814",
        "L2/R2 - tabs  |  L1/R1 - page  |  X - action  |  □ - cover/refresh  |  △ - language",
        "Queue", "USB PKGs", "PC Catalog",
        "Pause / Resume", "Stop", "Remove", "Clear finished", "Install",
        "APU Temp", "No USB PKGs found", "Connect SENDER on PC",
        "PAUSED", "STOPPED", "X - INSTALL", "X - QUEUE",
        "ON USB", "ON PC", "Loading PC catalog...", "Loading...", "Scanning USB...",
        "FW", "KB", "MB", "GB", "err"
    },
    // 2: Español
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "EN LÍNEA", "SIN CONEXIÓN", "COMPLETADO", "DESCARGANDO", "INSTALANDO",
        "EN COLA", "PREPARANDO", "ERROR",
        "ID", "CAT", "ICONO", "TÍTULO", "TITLE ID", "TAMAÑO", "ESTADO", "PROGRESO",
        "JUEGO", "PARCHE", "DLC", "TEMA",
        "Gestionar tarea", "Eliminar / cancelar tarea", "Volver (Círculo)",
        "X - elegir", "Pulsa cualquier botón para cerrar", "△ Cambiar idioma",
        "Sin icono disponible", "Tarea detenida", "Tarea eliminada de la lista",
        "Sin fondo", "Sistema listo", "Esperando paquetes...", "Español",
        "Almacenamiento", "libres de", "¡No hay suficiente espacio libre!", "Poco espacio",
        "Modelo", "UDP baliza: 12814",
        "L2/R2 - pestañas  |  L1/R1 - página  |  X - acción  |  □ - portada/actualizar  |  △ - idioma",
        "Cola", "USB PKG", "Catálogo PC",
        "Pausar / Reanudar", "Detener", "Eliminar", "Limpiar completados", "Instalar",
        "Temp. APU", "No se encontraron USB PKG", "Conecta SENDER en PC",
        "PAUSADO", "DETENIDO", "X - INSTALAR", "X - A COLA",
        "EN USB", "EN PC", "Cargando catálogo PC...", "Cargando...", "Escaneando USB...",
        "FW", "KB", "MB", "GB", "err"
    },
    // 3: Français
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "EN LIGNE", "HORS LIGNE", "TERMINÉ", "TÉLÉCHARGEMENT", "INSTALLATION",
        "EN ATTENTE", "PRÉPARATION", "ERREUR",
        "ID", "CAT", "ICÔNE", "TITRE", "TITLE ID", "TAILLE", "STATUT", "PROGRESSION",
        "JEU", "MAJ", "DLC", "THÈME",
        "Gérer la tâche", "Supprimer / annuler la tâche", "Retour (Cercle)",
        "X - choisir", "Appuyez sur une touche pour fermer", "△ Changer de langue",
        "Aucune icône disponible", "Tâche arrêtée", "Tâche supprimée de la liste",
        "Pas d'arrière-plan", "Système prêt", "En attente de paquets...", "Français",
        "Stockage", "libre sur", "Espace disque libre insuffisant !", "Espace faible",
        "Modèle", "UDP balise: 12814",
        "L2/R2 - onglets  |  L1/R1 - page  |  X - action  |  □ - jaquette/actualiser  |  △ - langue",
        "File", "PKG USB", "Catalogue PC",
        "Pause / Reprendre", "Arrêter", "Supprimer", "Effacer terminés", "Installer",
        "Temp APU", "Aucun PKG USB trouvé", "Connectez SENDER sur PC",
        "EN PAUSE", "ARRÊTÉ", "X - INSTALLER", "X - FILE",
        "SUR USB", "SUR PC", "Chargement du catalogue PC...", "Chargement...", "Analyse USB...",
        "FW", "Ko", "Mo", "Go", "err"
    },
    // 4: Italiano
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "ONLINE", "OFFLINE", "COMPLETATO", "SCARICAMENTO", "INSTALLAZIONE",
        "IN CODA", "PREPARAZIONE", "ERRORE",
        "ID", "CAT", "ICONA", "TITOLO", "TITLE ID", "DIM.", "STATO", "AVANZAM.",
        "GIOCO", "PATCH", "DLC", "TEMA",
        "Gestisci attività", "Elimina / annulla attività", "Indietro (Cerchio)",
        "X - seleziona", "Premi un pulsante per chiudere", "△ Cambia lingua",
        "Nessuna icona disponibile", "Attività fermata", "Attività rimossa dalla lista",
        "Nessuno sfondo", "Sistema pronto", "In attesa di pacchetti...", "Italiano",
        "Archiviazione", "liberi su", "Spazio libero su disco insufficiente!", "Poco spazio",
        "Modello", "UDP ricerca: 12814",
        "L2/R2 - schede  |  L1/R1 - pagina  |  X - azione  |  □ - cover/aggiorna  |  △ - lingua",
        "Coda", "PKG USB", "Catalogo PC",
        "Pausa / Riprendi", "Ferma", "Rimuovi", "Pulisci completati", "Installa",
        "Temp. APU", "Nessun PKG USB trovato", "Collega SENDER sul PC",
        "IN PAUSA", "FERMATO", "X - INSTALLA", "X - IN CODA",
        "SU USB", "SU PC", "Caricamento catalogo PC...", "Caricamento...", "Scansione USB...",
        "FW", "KB", "MB", "GB", "err"
    },
    // 5: Português (Brasil)
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "ONLINE", "OFFLINE", "CONCLUÍDO", "BAIXANDO", "INSTALANDO",
        "NA FILA", "PREPARANDO", "ERRO",
        "ID", "CAT", "ÍCONE", "TÍTULO", "TITLE ID", "TAMANHO", "STATUS", "PROGRESSO",
        "JOGO", "ATUALIZ.", "DLC", "TEMA",
        "Gerenciar tarefa", "Remover / cancelar tarefa", "Voltar (Círculo)",
        "X - selecionar", "Pressione qualquer botão para fechar", "△ Mudar idioma",
        "Sem ícone disponível", "Tarefa parada", "Tarefa removida da lista",
        "Sem fundo", "Sistema pronto", "Aguardando pacotes...", "Português (Brasil)",
        "Armazenamento", "livres de", "Espaço livre em disco insuficiente!", "Pouco espaço",
        "Modelo", "UDP busca: 12814",
        "L2/R2 - abas  |  L1/R1 - página  |  X - ação  |  □ - capa/atualizar  |  △ - idioma",
        "Fila", "PKG USB", "Catálogo PC",
        "Pausar / Retomar", "Parar", "Remover", "Limpar concluídos", "Instalar",
        "Temp. APU", "Nenhum PKG USB encontrado", "Conecte o SENDER no PC",
        "PAUSADO", "PARADO", "X - INSTALAR", "X - NA FILA",
        "NO USB", "NO PC", "Carregando catálogo PC...", "Carregando...", "Verificando USB...",
        "FW", "KB", "MB", "GB", "erro"
    },
    // 6: Tiếng Việt
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "TRỰC TUYẾN", "NGOẠI TUYẾN", "HOÀN TẤT", "ĐANG TẢI", "ĐANG CÀI",
        "CHỜ XỬ LÝ", "CHUẨN BỊ", "LỖI",
        "ID", "LOẠI", "BIỂU TƯỢNG", "TÊN", "TITLE ID", "CỠ", "TRẠNG THÁI", "TIẾN ĐỘ",
        "GAME", "BẢN VÁ", "DLC", "CHỦ ĐỀ",
        "Quản lý tác vụ", "Xóa / hủy tác vụ", "Quay lại (Tròn)",
        "X - chọn", "Nhấn phím bất kỳ để đóng", "△ Đổi ngôn ngữ",
        "Không có biểu tượng", "Đã dừng tác vụ", "Đã xóa khỏi danh sách",
        "Không có nền", "Hệ thống sẵn sàng", "Đang chờ gói PKG...", "Tiếng Việt",
        "Lưu trữ", "trống /", "Không đủ dung lượng ổ đĩa trống!", "Sắp hết chỗ",
        "Mẫu máy", "UDP dò: 12814",
        "L2/R2 - tab  |  L1/R1 - trang  |  X - chọn  |  □ - ảnh/làm mới  |  △ - ngôn ngữ",
        "Hàng đợi", "PKG USB", "Danh mục PC",
        "Tạm dừng / Tiếp tục", "Dừng", "Xóa", "Dọn mục xong", "Cài đặt",
        "Nhiệt APU", "Không thấy PKG trên USB", "Kết nối SENDER trên PC",
        "TẠM DỪNG", "ĐÃ DỪNG", "X - CÀI ĐẶT", "X - VÀO HÀNG",
        "TRÊN USB", "TRÊN PC", "Đang tải danh mục PC...", "Đang tải...", "Đang quét USB...",
        "FW", "KB", "MB", "GB", "lỗi"
    },
    // 7: Беларуская
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "У СЕТЦЫ", "АФЛАЙН", "ЗАВЕРШАНА", "СПАМПОЎКА", "УСТАЛЁЎКА",
        "У ЧАРЗЕ", "ПАДРЫХТОЎКА", "ПАМЫЛКА",
        "ID", "ТЫП", "ІКОНКА", "НАЗВА", "TITLE ID", "ПАМЕР", "СТАТУС", "ПРАГРЭС",
        "ГУЛЬНЯ", "ПАТЧ", "DLC", "ТЭМА",
        "Кіраванне задачай", "Выдаліць / адмяніць задачу", "Назад (Круг)",
        "X - выбар", "Націсніце любую кнопку для закрыцця", "△ Змяніць мову",
        "Іконка адсутнічае", "Задача спынена", "Задача выдалена са спісу",
        "Няма фону", "Сістэма гатова", "Чаканне пакетаў...", "Беларуская",
        "Сховішча", "вольна з", "Недастаткова вольнага месца на дыску!", "Мала месца",
        "Мадэль", "UDP пошук: 12814",
        "L2/R2 - укладкі  |  L1/R1 - старонка  |  X - дзеянне  |  □ - вокладка/абнавіць  |  △ - мова",
        "Чарга", "USB PKG", "Каталог ПК",
        "Паўза / Працягнуць", "Спыніць", "Выдаліць", "Ачысціць завершаныя", "Усталяваць",
        "Тэмп. APU", "USB PKG не знойдзены", "Падключыце SENDER на ПК",
        "ПАЎЗА", "СПЫНЕНА", "X - УСТАЛЯВАЦЬ", "X - У ЧАРГУ",
        "НА USB", "НА ПК", "Загрузка каталога ПК...", "Загрузка...", "Сканаванне USB...",
        "ПЗ", "КБ", "МБ", "ГБ", "памылка"
    },
    // 8: Русский
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "В СЕТИ", "ОФФЛАЙН", "ЗАВЕРШЕНО", "СКАЧИВАНИЕ", "УСТАНОВКА",
        "В ОЧЕРЕДИ", "ПОДГОТОВКА", "ОШИБКА",
        "ID", "ТИП", "ИКОНКА", "НАЗВАНИЕ", "TITLE ID", "РАЗМЕР", "СТАТУС", "ПРОГРЕСС",
        "ИГРА", "ПАТЧ", "DLC", "ТЕМА",
        "Управление задачей", "Удалить / отменить задачу", "Назад (Круг)",
        "X - выбор", "Нажмите любую кнопку для закрытия", "△ Сменить язык",
        "Иконка отсутствует", "Задача остановлена", "Задача удалена из списка",
        "Нет фона", "Система готова", "Ожидание пакетов...", "Русский",
        "Хранилище", "свободно из", "Недостаточно свободного места на диске!", "Мало места",
        "Модель", "UDP поиск: 12814",
        "L2/R2 - вкладки  |  L1/R1 - страница  |  X - действие  |  □ - обложка/обновить  |  △ - язык",
        "Очередь", "USB PKG", "Каталог ПК",
        "Пауза / Продолжить", "Остановить", "Удалить", "Очистить завершенные", "Установить",
        "Темп. APU", "USB PKG не найдены", "Подключите SENDER на ПК",
        "ПАУЗА", "ОСТАНОВЛЕНО", "X - УСТАНОВИТЬ", "X - В ОЧЕРЕДЬ",
        "НА USB", "НА ПК", "Загрузка каталога ПК...", "Загрузка...", "Сканирование USB...",
        "ПО", "КБ", "МБ", "ГБ", "ошибка"
    },
    // 9: Українська
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "У МЕРЕЖІ", "ОФЛАЙН", "ЗАВЕРШЕНО", "ЗАВАНТАЖЕННЯ", "ВСТАНОВЛЕННЯ",
        "У ЧЕРЗІ", "ПІДГОТОВКА", "ПОМИЛКА",
        "ID", "ТИП", "ІКОНКА", "НАЗВА", "TITLE ID", "РОЗМІР", "СТАТУС", "ПРОГРЕС",
        "ГРА", "ПАТЧ", "DLC", "ТЕМА",
        "Керування задачею", "Видалити / скасувати задачу", "Назад (Коло)",
        "X - вибір", "Натисніть будь-яку кнопку для закриття", "△ Змінити мову",
        "Іконка відсутня", "Задачу зупинено", "Задачу видалено зі списку",
        "Немає фону", "Система готова", "Очікування пакетів...", "Українська",
        "Сховище", "вільно з", "Недостатньо вільного місця на диску!", "Мало місця",
        "Модель", "UDP пошук: 12814",
        "L2/R2 - вкладки  |  L1/R1 - сторінка  |  X - дія  |  □ - обкладинка/оновити  |  △ - мова",
        "Черга", "USB PKG", "Каталог ПК",
        "Пауза / Продовжити", "Зупинити", "Видалити", "Очистити завершені", "Встановити",
        "Темп. APU", "USB PKG не знайдено", "Підключіть SENDER на ПК",
        "ПАУЗА", "ЗУПИНЕНО", "X - ВСТАНОВИТИ", "X - У ЧЕРГУ",
        "НА USB", "НА ПК", "Завантаження каталогу ПК...", "Завантаження...", "Сканування USB...",
        "ПЗ", "КБ", "МБ", "ГБ", "помилка"
    },
    // 10: اردو
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "آن لائن", "آف لائن", "مکمل", "ڈاؤن لوڈ", "انسٹالیشن",
        "قطار میں", "تیاری", "خرابی",
        "ID", "قسم", "آئیکن", "نام", "TITLE ID", "سائز", "حالت", "پیشرفت",
        "گیم", "پیچ", "DLC", "تھیم",
        "ٹاسک مینیج", "ٹاسک حذف / منسوخ", "واپس (دائرہ)",
        "X - منتخب", "بند کرنے کے لیے کوئی بٹن دبائیں", "△ زبان بدلیں",
        "آئیکن موجود نہیں", "ٹاسک رک گیا", "فہرست سے حذف",
        "پس منظر نہیں", "سسٹم تیار", "پیکجز کا انتظار...", "اردو",
        "اسٹوریج", "خالی از", "ڈسک پر کافی جگہ نہیں!", "کم جگہ",
        "ماڈل", "UDP تلاش: 12814",
        "L2/R2 - ٹیبز  |  L1/R1 - صفحہ  |  X - عمل  |  □ - کور/ریفریش  |  △ - زبان",
        "قطار", "USB PKG", "PC کیٹلاگ",
        "توقف / جاری", "روکیں", "حذف کریں", "مکمل صاف کریں", "انسٹال کریں",
        "APU درجہ", "USB PKG نہیں ملا", "PC پر SENDER جوڑیں",
        "رکا ہوا", "بند", "X - انسٹال", "X - قطار",
        "USB پر", "PC پر", "PC کیٹلاگ لوڈ...", "لوڈ ہو رہا ہے...", "USB اسکین...",
        "FW", "KB", "MB", "GB", "خرابی"
    },
    // 11: العربية
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "متصل", "غير متصل", "مكتمل", "تنزيل", "تثبيت",
        "قيد الانتظار", "تحضير", "خطأ",
        "ID", "النوع", "أيقونة", "العنوان", "TITLE ID", "الحجم", "الحالة", "التقدم",
        "لعبة", "تحديث", "DLC", "سمة",
        "إدارة المهمة", "حذف / إلغاء المهمة", "رجوع (دائرة)",
        "X - اختيار", "اضغط أي زر للإغلاق", "△ تغيير اللغة",
        "لا توجد أيقونة", "تم إيقاف المهمة", "تمت الإزالة من القائمة",
        "بدون خلفية", "النظام جاهز", "بانتظار الحزم...", "العربية",
        "التخزين", "متاح من", "مساحة القرص الحرة غير كافية!", "مساحة منخفضة",
        "الطراز", "UDP بحث: 12814",
        "L2/R2 - تبويبات  |  L1/R1 - صفحة  |  X - إجراء  |  □ - غلاف/تحديث  |  △ - لغة",
        "القائمة", "USB PKG", "كتالوج PC",
        "إيقاف مؤقت / استئناف", "إيقاف", "إزالة", "مسح المكتمل", "تثبيت",
        "حرارة APU", "لم يتم العثور على USB PKG", "صل SENDER على PC",
        "متوقف مؤقتا", "متوقف", "X - تثبيت", "X - للقائمة",
        "على USB", "على PC", "جاري تحميل الكتالوج...", "جاري التحميل...", "فحص USB...",
        "FW", "KB", "MB", "GB", "خطأ"
    },
    // 12: हिन्दी
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "ऑनलाइन", "ऑफ़लाइन", "पूर्ण", "डाउनलोड", "इंस्टॉल",
        "कतार में", "तैयारी", "त्रुटि",
        "ID", "श्रेणी", "आइकन", "शीर्षक", "TITLE ID", "आकार", "स्थिति", "प्रगति",
        "गेम", "पैच", "DLC", "थीम",
        "कार्य प्रबंधन", "हटाएं / रद्द करें", "वापस (वृत्त)",
        "X - चुनें", "बंद करने के लिए कोई बटन दबाएं", "△ भाषा बदलें",
        "आइकन उपलब्ध नहीं", "कार्य रोका गया", "सूची से हटाया गया",
        "कोई बैकग्राउंड नहीं", "सिस्टम तैयार", "पैकेज की प्रतीक्षा...", "हिन्दी",
        "स्टोरेज", "खाली /", "डिस्क में पर्याप्त स्थान नहीं है!", "कम स्थान",
        "मॉडल", "UDP खोज: 12814",
        "L2/R2 - टैब  |  L1/R1 - पेज  |  X - क्रिया  |  □ - कवर/रीफ़्रेश  |  △ - भाषा",
        "कतार", "USB PKG", "PC कैटलॉग",
        "रोकें / जारी रखें", "बंद करें", "हटाएं", "पूर्ण साफ करें", "इंस्टॉल करें",
        "APU ताप", "कोई USB PKG नहीं मिला", "PC पर SENDER जोड़ें",
        "रुका हुआ", "बंद", "X - इंस्टॉल", "X - कतार",
        "USB पर", "PC पर", "PC कैटलॉग लोड...", "लोड हो रहा है...", "USB स्कैन...",
        "FW", "KB", "MB", "GB", "त्रुटि"
    },
    // 13: বাংলা
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "অনলাইন", "অফলাইন", "সম্পন্ন", "ডাউনলোড", "ইনস্টল",
        "অপেক্ষায়", "প্রস্তুতি", "ত্রুটি",
        "ID", "ধরন", "আইকন", "শিরোনাম", "TITLE ID", "আকার", "অবস্থা", "অগ্রগতি",
        "গেম", "প্যাচ", "DLC", "থিম",
        "কাজ পরিচালনা", "মুছুন / বাতিল করুন", "ফিরে যান (বৃত্ত)",
        "X - নির্বাচন", "বন্ধ করতে যেকোনো বোতাম চাপুন", "△ ভাষা বদলান",
        "কোনো আইকন নেই", "কাজ থামানো হয়েছে", "তালিকা থেকে সরানো হয়েছে",
        "পটভূমি নেই", "সিস্টেম প্রস্তুত", "প্যাকেজের অপেক্ষায়...", "বাংলা",
        "স্টোরেজ", "ফাঁকা /", "ডিস্কে পর্যাপ্ত ফাঁকা জায়গা নেই!", "কম জায়গা",
        "মডেল", "UDP সন্ধান: 12814",
        "L2/R2 - ট্যাব  |  L1/R1 - পাতা  |  X - কাজ  |  □ - কভার/রিফ্রেশ  |  △ - ভাষা",
        "সারি", "USB PKG", "PC ক্যাটালগ",
        "বিরতি / চালু", "থামান", "সরান", "সম্পন্ন মুছুন", "ইনস্টল করুন",
        "APU তাপ", "কোনো USB PKG পাওয়া যায়নি", "PC তে SENDER সংযুক্ত করুন",
        "বিরতিতে", "থামানো", "X - ইনস্টল", "X - সারিতে",
        "USB তে", "PC তে", "PC ক্যাটালগ লোড...", "লোড হচ্ছে...", "USB স্ক্যান...",
        "FW", "KB", "MB", "GB", "ত্রুটি"
    },
    // 14: 日本語
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "オンライン", "オフライン", "完了", "ダウンロード中", "インストール中",
        "待機中", "準備中", "エラー",
        "ID", "種別", "アイコン", "タイトル", "TITLE ID", "サイズ", "状態", "進行度",
        "ゲーム", "更新", "DLC", "テーマ",
        "タスク管理", "タスク削除 / 中止", "戻る (丸ボタン)",
        "X - 選択", "ボタンを押して閉じる", "△ 言語変更",
        "アイコンなし", "タスク停止", "タスクをリストから削除",
        "背景なし", "準備完了", "パッケージ待機中...", "日本語",
        "ストレージ", "空き / 合計", "本体ストレージの空き容量が不足しています！", "容量低下",
        "モデル", "UDP 検出: 12814",
        "L2/R2 - タブ  |  L1/R1 - ページ  |  X - 操作  |  □ - カバー/更新  |  △ - 言語",
        "キュー", "USB PKG", "PC カタログ",
        "一時停止 / 再開", "停止", "削除", "完了を削除", "インストール",
        "APU 温度", "USB PKG が見つかりません", "PC で SENDER を接続してください",
        "一時停止", "停止", "X - インストール", "X - キュー追加",
        "USB 内", "PC 上", "PC カタログ読込中...", "読込中...", "USB スキャン中...",
        "FW", "KB", "MB", "GB", "エラー"
    },
    // 15: 简体中文
    {
        "STORM PS4 PKG INSTALLER 2.1.3",
        "在线", "离线", "已完成", "下载中", "安装中",
        "排队中", "准备中", "错误",
        "序号", "类别", "图标", "标题", "TITLE ID", "大小", "状态", "进度",
        "游戏", "更新", "DLC", "主题",
        "管理任务", "删除 / 取消任务", "返回 (圆形键)",
        "X - 确认", "按任意键关闭", "△ 切换语言",
        "无可用图标", "任务已停止", "任务已从列表移除",
        "无背景", "系统就绪", "等待安装包...", "简体中文",
        "存储空间", "可用 / 共", "主机磁盘剩余空间不足！", "空间不足",
        "型号", "UDP 发现: 12814",
        "L2/R2 - 标签页  |  L1/R1 - 翻页  |  X - 操作  |  □ - 封面/刷新  |  △ - 语言",
        "队列", "USB PKG", "PC 目录",
        "暂停 / 继续", "停止", "移除", "清除已完成", "安装",
        "APU 温度", "未找到 USB PKG", "请在 PC 上连接 SENDER",
        "已暂停", "已停止", "X - 安装", "X - 加入队列",
        "USB 本地", "PC 远程", "正在加载 PC 目录...", "加载中...", "正在扫描 USB...",
        "系统", "KB", "MB", "GB", "错误"
    }
};

static AppLanguage DetectOrbisSystemLanguage() {
    typedef int (*PfnSceSystemServiceParamGetInt)(int, int*);
    PfnSceSystemServiceParamGetInt pfn =
        (PfnSceSystemServiceParamGetInt)dlsym(RTLD_DEFAULT, "sceSystemServiceParamGetInt");
    if (!pfn) {
        pfn = (PfnSceSystemServiceParamGetInt)dlsym(RTLD_DEFAULT, "sceSystemServiceGetParamInt");
    }
    if (!pfn) {
        int mod = sceKernelLoadStartModule("/system/common/lib/libSceSystemService.sprx", 0, NULL, 0, NULL, NULL);
        if (mod >= 0) {
            void* sym = NULL;
            if (sceKernelDlsym(mod, "sceSystemServiceParamGetInt", &sym) == 0 && sym) {
                pfn = (PfnSceSystemServiceParamGetInt)sym;
            }
            Log("Localization: loaded libSceSystemService.sprx mod=%d sym=%p", mod, sym);
        }
    }

    int langCode = -1;
    if (pfn) {
        int res = pfn(1, &langCode); // 1 = ORBIS_SYSTEM_SERVICE_PARAM_ID_LANG
        Log("Localization: sceSystemServiceParamGetInt(1) ret=0x%08X langCode=%d", res, langCode);
        if (res != 0) langCode = -1;
    } else {
        Log("Localization: sceSystemServiceParamGetInt not available");
    }

    // Orbis OS language IDs -> 16-language registry
    switch (langCode) {
        case 0:  return AppLanguage::Japanese;
        case 2:
        case 22: return AppLanguage::French;
        case 3:
        case 20: return AppLanguage::Spanish;
        case 4:  return AppLanguage::German;
        case 5:  return AppLanguage::Italian;
        case 7:
        case 17: return AppLanguage::PortugueseBR;
        case 8:  return AppLanguage::Russian;
        case 10:
        case 11: return AppLanguage::Chinese;
        case 21: return AppLanguage::Arabic;
        case 28: return AppLanguage::Vietnamese;
        case 29: return AppLanguage::Ukrainian;
        case 1:
        case 18:
        default: return AppLanguage::English;
    }
}

void Localization_Init() {
    // 1. Check saved user override (supports new code format "RU"/"EN" and legacy numeric 0..5)
    FILE* f = fopen("/data/sppi_lang.ini", "r");
    if (f) {
        char buf[32] = {0};
        if (fgets(buf, sizeof(buf), f)) {
            char* nl = strpbrk(buf, "\r\n ");
            if (nl) *nl = '\0';
            for (int i = 0; i < LANG_COUNT; i++) {
                if (strcasecmp(buf, s_langCodes[i]) == 0) {
                    s_currentLanguage = (AppLanguage)i;
                    fclose(f);
                    Log("Localization: Restored saved language: %s", s_langCodes[i]);
                    return;
                }
            }
            // Legacy 2.1.2 numeric IDs: 0=RU, 1=EN, 2=DE, 3=FR, 4=ZH, 5=JA
            char* endp = NULL;
            long legacy = strtol(buf, &endp, 10);
            if (endp && endp != buf && legacy >= 0 && legacy < 6) {
                static const AppLanguage legacyMap[6] = {
                    AppLanguage::Russian, AppLanguage::English, AppLanguage::German,
                    AppLanguage::French, AppLanguage::Chinese, AppLanguage::Japanese
                };
                s_currentLanguage = legacyMap[legacy];
                fclose(f);
                Log("Localization: Migrated legacy saved language %ld -> %s", legacy, Localization_GetLanguageCode());
                return;
            }
        }
        fclose(f);
    }

    // 2. Auto-detect Orbis OS language
    s_currentLanguage = DetectOrbisSystemLanguage();
    Log("Localization: Auto-detected system language: %d (%s)",
        (int)s_currentLanguage, Localization_GetLanguageCode());
}

AppLanguage Localization_GetLanguage() {
    return s_currentLanguage;
}

void Localization_SetLanguage(AppLanguage lang) {
    int idx = (int)lang;
    if (idx >= 0 && idx < LANG_COUNT) {
        s_currentLanguage = lang;
        FILE* f = fopen("/data/sppi_lang.ini", "w");
        if (f) {
            fprintf(f, "%s\n", s_langCodes[idx]);
            fclose(f);
            Log("Localization: Saved language preference: %s", s_langCodes[idx]);
        }
    }
}

AppLanguage Localization_CycleLanguage() {
    int next = ((int)s_currentLanguage + 1) % LANG_COUNT;
    Localization_SetLanguage((AppLanguage)next);
    return s_currentLanguage;
}

const char* Loc(StringId id) {
    int langIdx = (int)s_currentLanguage;
    if (langIdx < 0 || langIdx >= LANG_COUNT) langIdx = (int)AppLanguage::English;
    if (id < 0 || id >= STR_COUNT) return "";
    return s_translations[langIdx][id];
}

const char* LocCategory(const char* rawCategory) {
    if (!rawCategory) return Loc(STR_CAT_GAME);
    if (strcasecmp(rawCategory, "gd") == 0) return Loc(STR_CAT_GAME);
    if (strcasecmp(rawCategory, "gp") == 0) return Loc(STR_CAT_UPDATE);
    if (strcasecmp(rawCategory, "ac") == 0) return Loc(STR_CAT_DLC);
    if (strcasecmp(rawCategory, "th") == 0 || strcasecmp(rawCategory, "theme") == 0) return Loc(STR_CAT_THEME);
    return rawCategory;
}

const char* Localization_GetLanguageCode() {
    int idx = (int)s_currentLanguage;
    if (idx < 0 || idx >= LANG_COUNT) idx = (int)AppLanguage::English;
    return s_langCodes[idx];
}
