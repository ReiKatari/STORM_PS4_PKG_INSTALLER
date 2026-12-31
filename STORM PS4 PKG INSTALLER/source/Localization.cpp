#include "../include/Localization.h"
#ifndef STORM_PRX_DAEMON
#include "../include/UiRenderer.h"
#endif
#include "../include/Common.h"
#include <orbis/libkernel.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <pthread.h>
#include <atomic>

static constexpr int LANG_COUNT = (int)AppLanguage::COUNT;
static std::atomic<int> s_currentLanguage((int)AppLanguage::English);
static pthread_mutex_t s_locMutex = PTHREAD_MUTEX_INITIALIZER;
static int s_savedThemeIdx = 2;  // STORM MIDNIGHT default (STORM PRISM 5.0.0, DEF-038)
static int s_savedAccentIdx = 0; // Violet default
#ifdef STORM_PRX_DAEMON
static char s_savedThemeIdStr[64] = "midnight";
#endif

static const char* s_langCodes[LANG_COUNT] = {
    "DE", "EN", "ES", "FR", "IT", "PT", "VI", "BE",
    "RU", "UK", "UR", "AR", "HI", "BN", "JA", "ZH"
};

static const char* s_translations[LANG_COUNT][STR_COUNT] = {
    // 0: Deutsch
    {
        "STORM PS4 PKG INSTALLER",
        "Online", "Offline", "Abgeschlossen", "Herunterladen", "Installation",
        "Warteschlange", "Vorbereitung", "Fehler",
        "ID", "Typ", "Symbol", "Titel", "Title ID", "Größe", "Status", "Fortschritt",
        "Spiel", "Update", "DLC", "Design",
        "Aufgabe verwalten", "Aufgabe löschen / abbrechen", "Zurück (Kreis)",
        "X - auswählen", "Beliebige Taste zum Schließen", "△ Sprache ändern",
        "Kein Symbol verfügbar", "Aufgabe angehalten", "Aufgabe aus Liste entfernt",
        "Kein Hintergrund", "System bereit", "Warte auf Pakete...", "Deutsch",
        "Speicher", "frei von", "Nicht genügend freier Speicherplatz!", "Wenig Speicher",
        "Modell", "UDP Suche: 12814",
        "L2/R2 - Tabs  |  L1/R1 - Seite  |  X - Aktion  |  □ - Cover/Aktualisieren  |  △ - Sprache  |  L3 - Design  |  R3 - Akzent",
        "Warteschlange", "USB PKGs", "PC-Katalog",
        "Pause / fortsetzen", "Stoppen", "Entfernen", "Fertige leeren", "Installieren",
        "APU", "Keine USB PKGs gefunden", "SENDER am PC verbinden",
        "Pausiert", "Gestoppt", "Installieren", "Warteschlange",
        "Auf USB", "Auf PC", "Lade PC-Katalog...", "Wird geladen...", "Durchsuche USB...",
        "Firmware", "KB", "MB", "GB", "Fehler",
        "Intern", "Extern", "Design", "Akzent"
    },
    // 1: English
    {
        "STORM PS4 PKG INSTALLER",
        "Online", "Offline", "Completed", "Downloading", "Installing",
        "Pending", "Preparing", "Error",
        "ID", "Type", "Icon", "Title", "Title ID", "Size", "Status", "Progress",
        "Game", "Update", "DLC", "Theme",
        "Manage task", "Delete / cancel task", "Back (Circle)",
        "X - select", "Press any button to close", "△ Change language",
        "No icon available", "Task stopped", "Task removed from list",
        "No background", "System ready", "Waiting for packages...", "English",
        "Storage", "free of", "Not enough free disk space!", "Low space",
        "Model", "UDP beacon: 12814",
        "L2/R2 - tabs  |  L1/R1 - page  |  X - action  |  □ - cover/refresh  |  △ - language  |  L3 - theme  |  R3 - accent",
        "Queue", "USB PKGs", "PC catalog",
        "Pause / resume", "Stop", "Remove", "Clear finished", "Install",
        "APU", "No USB PKGs found", "Connect SENDER on PC",
        "Paused", "Stopped", "Install", "Queue",
        "On USB", "On PC", "Loading PC catalog...", "Loading...", "Scanning USB...",
        "Firmware", "KB", "MB", "GB", "Error",
        "Internal", "External", "Theme", "Accent"
    },
    // 2: Español
    {
        "STORM PS4 PKG INSTALLER",
        "En línea", "Sin conexión", "Completado", "Descargando", "Instalando",
        "En cola", "Preparando", "Error",
        "ID", "Tipo", "Icono", "Título", "Title ID", "Tamaño", "Estado", "Progreso",
        "Juego", "Parche", "DLC", "Tema",
        "Gestionar tarea", "Eliminar / cancelar tarea", "Volver (Círculo)",
        "X - elegir", "Pulsa cualquier botón para cerrar", "△ Cambiar idioma",
        "Sin icono disponible", "Tarea detenida", "Tarea eliminada de la lista",
        "Sin fondo", "Sistema listo", "Esperando paquetes...", "Español",
        "Almacenamiento", "libres de", "¡No hay suficiente espacio libre!", "Poco espacio",
        "Modelo", "UDP baliza: 12814",
        "L2/R2 - pestañas  |  L1/R1 - página  |  X - acción  |  □ - portada/actualizar  |  △ - idioma  |  L3 - tema  |  R3 - acento",
        "Cola", "USB PKG", "Catálogo PC",
        "Pausar / reanudar", "Detener", "Eliminar", "Limpiar completados", "Instalar",
        "APU", "No se encontraron USB PKG", "Conecta SENDER en PC",
        "Pausado", "Detenido", "Instalar", "A cola",
        "En USB", "En PC", "Cargando catálogo PC...", "Cargando...", "Escaneando USB...",
        "Firmware", "KB", "MB", "GB", "Error",
        "Interno", "Externo", "Tema", "Acento"
    },
    // 3: Français
    {
        "STORM PS4 PKG INSTALLER",
        "En ligne", "Hors ligne", "Terminé", "Téléchargement", "Installation",
        "En attente", "Préparation", "Erreur",
        "ID", "Type", "Icône", "Titre", "Title ID", "Taille", "Statut", "Progression",
        "Jeu", "Mise à jour", "DLC", "Thème",
        "Gérer la tâche", "Supprimer / annuler la tâche", "Retour (Cercle)",
        "X - choisir", "Appuyez sur une touche pour fermer", "△ Changer de langue",
        "Aucune icône disponible", "Tâche arrêtée", "Tâche supprimée de la liste",
        "Pas d'arrière-plan", "Système prêt", "En attente de paquets...", "Français",
        "Stockage", "libre sur", "Espace disque libre insuffisant !", "Espace faible",
        "Modèle", "UDP balise: 12814",
        "L2/R2 - onglets  |  L1/R1 - page  |  X - action  |  □ - jaquette/actualiser  |  △ - langue  |  L3 - thème  |  R3 - accent",
        "File", "PKG USB", "Catalogue PC",
        "Pause / reprendre", "Arrêter", "Supprimer", "Effacer terminés", "Installer",
        "APU", "Aucun PKG USB trouvé", "Connectez SENDER sur PC",
        "En pause", "Arrêté", "Installer", "File",
        "Sur USB", "Sur PC", "Chargement du catalogue PC...", "Chargement...", "Analyse USB...",
        "Firmware", "Ko", "Mo", "Go", "Erreur",
        "Interne", "Externe", "Thème", "Accent"
    },
    // 4: Italiano
    {
        "STORM PS4 PKG INSTALLER",
        "Online", "Offline", "Completato", "Scaricamento", "Installazione",
        "In coda", "Preparazione", "Errore",
        "ID", "Tipo", "Icona", "Titolo", "Title ID", "Dimensione", "Stato", "Progresso",
        "Gioco", "Patch", "DLC", "Tema",
        "Gestisci attività", "Elimina / annulla attività", "Indietro (Cerchio)",
        "X - seleziona", "Premi un pulsante per chiudere", "△ Cambia lingua",
        "Nessuna icona disponibile", "Attività fermata", "Attività rimossa dalla lista",
        "Nessuno sfondo", "Sistema pronto", "In attesa di pacchetti...", "Italiano",
        "Archiviazione", "liberi su", "Spazio libero su disco insufficiente!", "Poco spazio",
        "Modello", "UDP ricerca: 12814",
        "L2/R2 - schede  |  L1/R1 - pagina  |  X - azione  |  □ - cover/aggiorna  |  △ - lingua  |  L3 - tema  |  R3 - accento",
        "Coda", "PKG USB", "Catalogo PC",
        "Pausa / riprendi", "Ferma", "Rimuovi", "Pulisci completati", "Installa",
        "APU", "Nessun PKG USB trovato", "Collega SENDER sul PC",
        "In pausa", "Fermato", "Installa", "In coda",
        "Su USB", "Su PC", "Caricamento catalogo PC...", "Caricamento...", "Scansione USB...",
        "Firmware", "KB", "MB", "GB", "Errore",
        "Interno", "Esterno", "Tema", "Accento"
    },
    // 5: Português (Brasil)
    {
        "STORM PS4 PKG INSTALLER",
        "Online", "Offline", "Concluído", "Baixando", "Instalando",
        "Na fila", "Preparando", "Erro",
        "ID", "Tipo", "Ícone", "Título", "Title ID", "Tamanho", "Status", "Progresso",
        "Jogo", "Atualização", "DLC", "Tema",
        "Gerenciar tarefa", "Remover / cancelar tarefa", "Voltar (Círculo)",
        "X - selecionar", "Pressione qualquer botão para fechar", "△ Mudar idioma",
        "Sem ícone disponível", "Tarefa parada", "Tarefa removida da lista",
        "Sem fundo", "Sistema pronto", "Aguardando pacotes...", "Português (Brasil)",
        "Armazenamento", "livres de", "Espaço livre em disco insuficiente!", "Pouco espaço",
        "Modelo", "UDP busca: 12814",
        "L2/R2 - abas  |  L1/R1 - página  |  X - ação  |  □ - capa/atualizar  |  △ - idioma  |  L3 - tema  |  R3 - destaque",
        "Fila", "PKG USB", "Catálogo PC",
        "Pausar / retomar", "Parar", "Remover", "Limpar concluídos", "Instalar",
        "APU", "Nenhum PKG USB encontrado", "Conecte o SENDER no PC",
        "Pausado", "Parado", "Instalar", "Na fila",
        "No USB", "No PC", "Carregando catálogo PC...", "Carregando...", "Verificando USB...",
        "Firmware", "KB", "MB", "GB", "Erro",
        "Interno", "Externo", "Tema", "Destaque"
    },
    // 6: Tiếng Việt
    {
        "STORM PS4 PKG INSTALLER",
        "Trực tuyến", "Ngoại tuyến", "Hoàn tất", "Đang tải", "Đang cài",
        "Chờ xử lý", "Chuẩn bị", "Lỗi",
        "ID", "Loại", "Biểu tượng", "Tên", "Title ID", "Kích thước", "Trạng thái", "Tiến độ",
        "Game", "Bản vá", "DLC", "Chủ đề",
        "Quản lý tác vụ", "Xóa / hủy tác vụ", "Quay lại (Tròn)",
        "X - chọn", "Nhấn phím bất kỳ để đóng", "△ Đổi ngôn ngữ",
        "Không có biểu tượng", "Đã dừng tác vụ", "Đã xóa khỏi danh sách",
        "Không có nền", "Hệ thống sẵn sàng", "Đang chờ gói PKG...", "Tiếng Việt",
        "Lưu trữ", "trống trong", "Không đủ dung lượng ổ đĩa trống!", "Sắp hết chỗ",
        "Mẫu máy", "UDP tìm kiếm: 12814",
        "L2/R2 - tab  |  L1/R1 - trang  |  X - chọn  |  □ - ảnh/làm mới  |  △ - ngôn ngữ  |  L3 - giao diện  |  R3 - màu nhấn",
        "Hàng đợi", "PKG USB", "Danh mục PC",
        "Tạm dừng / tiếp tục", "Dừng", "Xóa", "Dọn mục xong", "Cài đặt",
        "APU", "Không thấy PKG trên USB", "Kết nối SENDER trên PC",
        "Tạm dừng", "Đã dừng", "Cài đặt", "Vào hàng",
        "Trên USB", "Trên PC", "Đang tải danh mục PC...", "Đang tải...", "Đang quét USB...",
        "Firmware", "KB", "MB", "GB", "Lỗi",
        "Nội bộ", "Ngoài", "Giao diện", "Màu nhấn"
    },
    // 7: Беларуская
    {
        "STORM PS4 PKG INSTALLER",
        "У сетцы", "Афлайн", "Завершана", "Спампоўка", "Усталёўка",
        "У чарзе", "Падрыхтоўка", "Памылка",
        "ID", "Тып", "Іконка", "Назва", "Title ID", "Памер", "Статус", "Прагрэс",
        "Гульня", "Патч", "DLC", "Тэма",
        "Кіраванне задачай", "Выдаліць / адмяніць задачу", "Назад (Круг)",
        "X - выбар", "Націсніце любую кнопку для закрыцця", "△ Змяніць мову",
        "Іконка адсутнічае", "Задача спынена", "Задача выдалена са спісу",
        "Няма фону", "Сістэма гатова", "Чаканне пакетаў...", "Беларуская",
        "Сховішча", "вольна з", "Недастаткова вольнага месца на дыску!", "Мала месца",
        "Мадэль", "UDP пошук: 12814",
        "L2/R2 - укладкі  |  L1/R1 - старонка  |  X - дзеянне  |  □ - вокладка/абнавіць  |  △ - мова  |  L3 - тэма  |  R3 - акцэнт",
        "Чарга", "USB PKG", "Каталог ПК",
        "Паўза / працягнуць", "Спыніць", "Выдаліць", "Ачысціць завершаныя", "Усталяваць",
        "APU", "USB PKG не знойдзены", "Падключыце SENDER на ПК",
        "Паўза", "Спынена", "Усталяваць", "У чаргу",
        "На USB", "На ПК", "Загрузка каталога ПК...", "Загрузка...", "Сканаванне USB...",
        "Прашыўка", "КБ", "МБ", "ГБ", "Памылка",
        "Унутраны", "Знешні", "Тэма", "Акцэнт"
    },
    // 8: Русский
    {
        "STORM PS4 PKG INSTALLER",
        "В сети", "Оффлайн", "Завершено", "Скачивание", "Установка",
        "В очереди", "Подготовка", "Ошибка",
        "ID", "Тип", "Иконка", "Название", "Title ID", "Размер", "Статус", "Прогресс",
        "Игра", "Патч", "DLC", "Тема",
        "Управление задачей", "Удалить / отменить задачу", "Назад (Круг)",
        "X - выбор", "Нажмите любую кнопку для закрытия", "△ Сменить язык",
        "Иконка отсутствует", "Задача остановлена", "Задача удалена из списка",
        "Нет фона", "Система готова", "Ожидание пакетов...", "Русский",
        "Хранилище", "свободно из", "Недостаточно свободного места на диске!", "Мало места",
        "Модель", "UDP поиск: 12814",
        "L2/R2 - вкладки  |  L1/R1 - страница  |  X - действие  |  □ - обложка/обновить  |  △ - язык  |  L3 - тема  |  R3 - акцент",
        "Очередь", "USB PKG", "Каталог ПК",
        "Пауза / продолжить", "Остановить", "Удалить", "Очистить завершенные", "Установить",
        "APU", "USB PKG не найдены", "Подключите SENDER на ПК",
        "Пауза", "Остановлено", "Установить", "В очередь",
        "На USB", "На ПК", "Загрузка каталога ПК...", "Загрузка...", "Сканирование USB...",
        "Прошивка", "КБ", "МБ", "ГБ", "Ошибка",
        "Внутренний", "Внешний", "Тема", "Акцент"
    },
    // 9: Українська
    {
        "STORM PS4 PKG INSTALLER",
        "У мережі", "Офлайн", "Завершено", "Завантаження", "Встановлення",
        "У черзі", "Підготовка", "Помилка",
        "ID", "Тип", "Іконка", "Назва", "Title ID", "Розмір", "Статус", "Прогрес",
        "Гра", "Патч", "DLC", "Тема",
        "Керування задачею", "Видалити / скасувати задачу", "Назад (Коло)",
        "X - вибір", "Натисніть будь-яку кнопку для закриття", "△ Змінити мову",
        "Іконка відсутня", "Задачу зупинено", "Задачу видалено зі списку",
        "Немає фону", "Система готова", "Очікування пакетів...", "Українська",
        "Сховище", "вільно з", "Недостатньо вільного місця на диску!", "Мало місця",
        "Модель", "UDP пошук: 12814",
        "L2/R2 - вкладки  |  L1/R1 - сторінка  |  X - дія  |  □ - обкладинка/оновити  |  △ - мова  |  L3 - тема  |  R3 - акцент",
        "Черга", "USB PKG", "Каталог ПК",
        "Пауза / продовжити", "Зупинити", "Видалити", "Очистити завершені", "Встановити",
        "APU", "USB PKG не знайдено", "Підключіть SENDER на ПК",
        "Пауза", "Зупинено", "Встановити", "У чергу",
        "На USB", "На ПК", "Завантаження каталогу ПК...", "Завантаження...", "Сканування USB...",
        "Прошивка", "КБ", "МБ", "ГБ", "Помилка",
        "Внутрішній", "Зовнішній", "Тема", "Акцент"
    },
    // 10: اردو
    {
        "STORM PS4 PKG INSTALLER",
        "آن لائن", "آف لائن", "مکمل", "ڈاؤن لوڈ", "انسٹالیشن",
        "قطار میں", "تیاری", "خرابی",
        "ID", "قسم", "آئیکن", "نام", "Title ID", "سائز", "حالت", "پیشرفت",
        "گیم", "پیچ", "DLC", "تھیم",
        "ٹاسک مینیج", "ٹاسک حذف / منسوخ", "واپس (دائرہ)",
        "X - منتخب", "بند کرنے کے لیے کوئی بٹن دبائیں", "△ زبان بدلیں",
        "آئیکن موجود نہیں", "ٹاسک رک گیا", "فہرست سے حذف",
        "پس منظر نہیں", "سسٹم تیار", "پیکجز کا انتظار...", "اردو",
        "اسٹوریج", "خالی از", "ڈسک پر کافی جگہ نہیں!", "کم جگہ",
        "ماڈل", "UDP تلاش: 12814",
        "L2/R2 - ٹیبز  |  L1/R1 - صفحہ  |  X - عمل  |  □ - کور/ریفریش  |  △ - زبان  |  L3 - تھیم  |  R3 - رنگ",
        "قطار", "USB PKG", "PC کیٹلاگ",
        "توقف / جاری", "روکیں", "حذف کریں", "مکمل صاف کریں", "انسٹال کریں",
        "APU", "USB PKG نہیں ملا", "PC پر SENDER جوڑیں",
        "رکا ہوا", "بند", "انسٹال", "قطار",
        "USB پر", "PC پر", "PC کیٹلاگ لوڈ...", "لوڈ ہو رہا ہے...", "USB اسکین...",
        "فرم ویئر", "KB", "MB", "GB", "خرابی",
        "اندرونی", "بیرونی", "تھیم", "رنگ"
    },
    // 11: العربية
    {
        "STORM PS4 PKG INSTALLER",
        "متصل", "غير متصل", "مكتمل", "تنزيل", "تثبيت",
        "قيد الانتظار", "تحضير", "خطأ",
        "ID", "النوع", "أيقونة", "العنوان", "Title ID", "الحجم", "الحالة", "التقدم",
        "لعبة", "تحديث", "DLC", "سمة",
        "إدارة المهمة", "حذف / إلغاء المهمة", "رجوع (دائرة)",
        "X - اختيار", "اضغط أي زر للإغلاق", "△ تغيير اللغة",
        "لا توجد أيقونة", "تم إيقاف المهمة", "تمت الإزالة من القائمة",
        "بدون خلفية", "النظام جاهز", "بانتظار الحزم...", "العربية",
        "التخزين", "متاح من", "مساحة القرص الحرة غير كافية!", "مساحة منخفضة",
        "الطراز", "UDP بحث: 12814",
        "L2/R2 - تبويبات  |  L1/R1 - صفحة  |  X - إجراء  |  □ - غلاف/تحديث  |  △ - لغة  |  L3 - السمة  |  R3 - اللون",
        "القائمة", "USB PKG", "كتالوج PC",
        "إيقاف مؤقت / استئناف", "إيقاف", "إزالة", "مسح المكتمل", "تثبيت",
        "APU", "لم يتم العثور على USB PKG", "صل SENDER على PC",
        "متوقف مؤقتا", "متوقف", "تثبيت", "للقائمة",
        "على USB", "على PC", "جاري تحميل الكتالوج...", "جاري التحميل...", "فحص USB...",
        "النظام", "KB", "MB", "GB", "خطأ",
        "داخلي", "خارجي", "السمة", "اللون"
    },
    // 12: हिन्दी
    {
        "STORM PS4 PKG INSTALLER",
        "ऑनलाइन", "ऑफ़लाइन", "पूर्ण", "डाउनलोड", "इंस्टॉल",
        "कतार में", "तैयारी", "त्रुटि",
        "ID", "श्रेणी", "आइकन", "शीर्षक", "Title ID", "आकार", "स्थिति", "प्रगति",
        "गेम", "पैच", "DLC", "थीम",
        "कार्य प्रबंधन", "हटाएं / रद्द करें", "वापस (वृत्त)",
        "X - चुनें", "बंद करने के लिए कोई बटन दबाएं", "△ भाषा बदलें",
        "आइकन उपलब्ध नहीं", "कार्य रोका गया", "सूची से हटाया गया",
        "कोई बैकग्राउंड नहीं", "सिस्टम तैयार", "पैकेज की प्रतीक्षा...", "हिन्दी",
        "स्टोरेज", "खाली कुल", "डिस्क में पर्याप्त स्थान नहीं है!", "कम स्थान",
        "मॉडल", "UDP खोज: 12814",
        "L2/R2 - टैब  |  L1/R1 - पेज  |  X - क्रिया  |  □ - कवर/रीफ़्रेश  |  △ - भाषा  |  L3 - थीम  |  R3 - रंग",
        "कतार", "USB PKG", "PC कैटलॉग",
        "रोकें / जारी रखें", "बंद करें", "हटाएं", "पूर्ण साफ करें", "इंस्टॉल करें",
        "APU", "कोई USB PKG नहीं मिला", "PC पर SENDER जोड़ें",
        "रुका हुआ", "बंद", "इंस्टॉल", "कतार",
        "USB पर", "PC पर", "PC कैटलॉग लोड...", "लोड हो रहा है...", "USB स्कैन...",
        "फ़र्मवेयर", "KB", "MB", "GB", "त्रुटि",
        "आंतरिक", "बाहरी", "थीम", "रंग"
    },
    // 13: বাংলা
    {
        "STORM PS4 PKG INSTALLER",
        "অনলাইন", "অফলাইন", "সম্পন্ন", "ডাউনলোড", "ইনস্টল",
        "অপেক্ষায়", "প্রস্তুতি", "ত্রুটি",
        "ID", "ধরন", "আইকন", "শিরোনাম", "Title ID", "আকার", "অবস্থা", "অগ্রগতি",
        "গেম", "প্যাচ", "DLC", "থিম",
        "কাজ পরিচালনা", "মুছুন / বাতিল করুন", "ফিরে যান (বৃত্ত)",
        "X - নির্বাচন", "বন্ধ করতে যেকোনো বোতাম চাপুন", "△ ভাষা বদলান",
        "কোনো আইকন নেই", "কাজ থামানো হয়েছে", "তালিকা থেকে সরানো হয়েছে",
        "পটভূমি নেই", "সিস্টেম প্রস্তুত", "প্যাকেজের অপেক্ষায়...", "বাংলা",
        "স্টোরেজ", "ফাঁকা মোট", "ডিস্কে পর্যাপ্ত ফাঁকা জায়গা নেই!", "কম জায়গা",
        "মডেল", "UDP সন্ধান: 12814",
        "L2/R2 - ট্যাব  |  L1/R1 - পাতা  |  X - কাজ  |  □ - কভার/রিফ্রেশ  |  △ - ভাষা  |  L3 - থিম  |  R3 - রঙ",
        "সারি", "USB PKG", "PC ক্যাটালগ",
        "বিরতি / চালু", "থামান", "সরান", "সম্পন্ন মুছুন", "ইনস্টল করুন",
        "APU", "কোনো USB PKG পাওয়া যায়নি", "PC তে SENDER সংযুক্ত করুন",
        "বিরতিতে", "থামানো", "ইনস্টল", "সারিতে",
        "USB তে", "PC তে", "PC ক্যাটালগ লোড...", "লোড হচ্ছে...", "USB স্ক্যান...",
        "ফার্মওয়্যার", "KB", "MB", "GB", "ত্রুটি",
        "অভ্যন্তরীণ", "বাহ্যিক", "থিম", "রঙ"
    },
    // 14: 日本語
    {
        "STORM PS4 PKG INSTALLER",
        "オンライン", "オフライン", "完了", "ダウンロード中", "インストール中",
        "待機中", "準備中", "エラー",
        "ID", "種別", "アイコン", "タイトル", "Title ID", "サイズ", "状態", "進行度",
        "ゲーム", "更新", "DLC", "テーマ",
        "タスク管理", "タスク削除 / 中止", "戻る (丸ボタン)",
        "X - 選択", "ボタンを押して閉じる", "△ 言語変更",
        "アイコンなし", "タスク停止", "タスクをリストから削除",
        "背景なし", "準備完了", "パッケージ待機中...", "日本語",
        "ストレージ", "空き / 合計", "本体ストレージの空き容量が不足しています！", "容量低下",
        "モデル", "UDP 検出: 12814",
        "L2/R2 - タブ  |  L1/R1 - ページ  |  X - 操作  |  □ - カバー/更新  |  △ - 言語  |  L3 - テーマ  |  R3 - アクセント",
        "キュー", "USB PKG", "PC カタログ",
        "一時停止 / 再開", "停止", "削除", "完了を削除", "インストール",
        "APU", "USB PKG が見つかりません", "PC で SENDER を接続してください",
        "一時停止", "停止", "インストール", "キュー追加",
        "USB 内", "PC 上", "PC カタログ読込中...", "読込中...", "USB スキャン中...",
        "システム", "KB", "MB", "GB", "エラー",
        "本体", "拡張", "テーマ", "アクセント"
    },
    // 15: 简体中文
    {
        "STORM PS4 PKG INSTALLER",
        "在线", "离线", "已完成", "下载中", "安装中",
        "排队中", "准备中", "错误",
        "序号", "类别", "图标", "标题", "Title ID", "大小", "状态", "进度",
        "游戏", "更新", "DLC", "主题",
        "管理任务", "删除 / 取消任务", "返回 (圆形键)",
        "X - 确认", "按任意键关闭", "△ 切换语言",
        "无可用图标", "任务已停止", "任务已从列表移除",
        "无背景", "系统就绪", "等待安装包...", "简体中文",
        "存储空间", "可用 / 共", "主机磁盘剩余空间不足！", "空间不足",
        "型号", "UDP 发现: 12814",
        "L2/R2 - 标签页  |  L1/R1 - 翻页  |  X - 操作  |  □ - 封面/刷新  |  △ - 语言  |  L3 - 主题  |  R3 - 强调色",
        "队列", "USB PKG", "PC 目录",
        "暂停 / 继续", "停止", "移除", "清除已完成", "安装",
        "APU", "未找到 USB PKG", "请在 PC 上连接 SENDER",
        "已暂停", "已停止", "安装", "加入队列",
        "USB 本地", "PC 远程", "正在加载 PC 目录...", "加载中...", "正在扫描 USB...",
        "系统", "KB", "MB", "GB", "错误",
        "内置", "外置", "主题", "强调色"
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

    // Orbis OS language IDs -> canonical 16-language registry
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
        case 30: return AppLanguage::Hindi;
        case 1:
        case 18:
        default: return AppLanguage::English;
    }
}

static void PersistSettingsIniLocked() {
    FILE* f = fopen("/data/sppi_settings.ini", "w");
    if (!f) return;
    int langIdx = s_currentLanguage.load(std::memory_order_relaxed);
    if (langIdx < 0 || langIdx >= LANG_COUNT) langIdx = (int)AppLanguage::English;
#ifdef STORM_PRX_DAEMON
    const char* themeIdStr = s_savedThemeIdStr[0] ? s_savedThemeIdStr : "midnight";
#else
    const char* themeIdStr = UiRenderer_GetThemeId(s_savedThemeIdx);
#endif
    fprintf(f, "lang=%s\ntheme=%s\naccent=%d\n",
            s_langCodes[langIdx],
            themeIdStr,
            s_savedAccentIdx);
    fclose(f);
}

void Localization_Init() {
    pthread_mutex_lock(&s_locMutex);
    bool langRestored = false;
    s_savedThemeIdx = 2;  // STORM MIDNIGHT default (DEF-038)
    s_savedAccentIdx = 0; // Violet default
#ifdef STORM_PRX_DAEMON
    strncpy(s_savedThemeIdStr, "midnight", sizeof(s_savedThemeIdStr) - 1);
    s_savedThemeIdStr[sizeof(s_savedThemeIdStr) - 1] = '\0';
#endif

    // 1. Load unified /data/sppi_settings.ini (lang, theme, accent)
    FILE* sf = fopen("/data/sppi_settings.ini", "r");
    if (sf) {
        char line[128];
        while (fgets(line, sizeof(line), sf)) {
            char* nl = strpbrk(line, "\r\n");
            if (nl) *nl = '\0';
            if (strncmp(line, "lang=", 5) == 0) {
                const char* val = line + 5;
                for (int i = 0; i < LANG_COUNT; i++) {
                    if (strcasecmp(val, s_langCodes[i]) == 0) {
                        s_currentLanguage.store(i, std::memory_order_relaxed);
                        langRestored = true;
                        break;
                    }
                }
            } else if (strncmp(line, "theme=", 6) == 0) {
#ifdef STORM_PRX_DAEMON
                strncpy(s_savedThemeIdStr, line + 6, sizeof(s_savedThemeIdStr) - 1);
                s_savedThemeIdStr[sizeof(s_savedThemeIdStr) - 1] = '\0';
#else
                int idx = UiRenderer_FindThemeIndex(line + 6);
                if (idx >= 0 && idx < STORM_THEME_COUNT) s_savedThemeIdx = idx;
#endif
            } else if (strncmp(line, "accent=", 7) == 0) {
                int acc = atoi(line + 7);
#ifdef STORM_PRX_DAEMON
                if (acc >= 0 && acc < 13) s_savedAccentIdx = acc;
#else
                if (acc >= 0 && acc < STORM_ACCENT_COUNT) s_savedAccentIdx = acc;
#endif
            }
        }
        fclose(sf);
        if (langRestored) {
#ifdef STORM_PRX_DAEMON
            int aIdx = s_savedAccentIdx;
            char themeBuf[64];
            strncpy(themeBuf, s_savedThemeIdStr, sizeof(themeBuf) - 1);
            themeBuf[sizeof(themeBuf) - 1] = '\0';
            pthread_mutex_unlock(&s_locMutex);
            Log("Localization: Restored sppi_settings.ini (lang=%s theme=%s accent=%d)",
                Localization_GetLanguageCode(), themeBuf, aIdx);
#else
            int tIdx = s_savedThemeIdx;
            int aIdx = s_savedAccentIdx;
            pthread_mutex_unlock(&s_locMutex);
            Log("Localization: Restored sppi_settings.ini (lang=%s theme=%s accent=%d)",
                Localization_GetLanguageCode(), UiRenderer_GetThemeId(tIdx), aIdx);
#endif
            return;
        }
    }

    // 2. Fallback / migrate legacy /data/sppi_lang.ini
    FILE* f = fopen("/data/sppi_lang.ini", "r");
    if (f) {
        char buf[32] = {0};
        if (fgets(buf, sizeof(buf), f)) {
            char* nl = strpbrk(buf, "\r\n ");
            if (nl) *nl = '\0';
            for (int i = 0; i < LANG_COUNT; i++) {
                if (strcasecmp(buf, s_langCodes[i]) == 0) {
                    s_currentLanguage.store(i, std::memory_order_relaxed);
                    langRestored = true;
                    break;
                }
            }
            if (!langRestored) {
                char* endp = NULL;
                long legacy = strtol(buf, &endp, 10);
                if (endp && endp != buf && legacy >= 0 && legacy < 6) {
                    static const AppLanguage legacyMap[6] = {
                        AppLanguage::Russian, AppLanguage::English, AppLanguage::German,
                        AppLanguage::French, AppLanguage::Chinese, AppLanguage::Japanese
                    };
                    s_currentLanguage.store((int)legacyMap[legacy], std::memory_order_relaxed);
                    langRestored = true;
                }
            }
        }
        fclose(f);
        if (langRestored) {
            PersistSettingsIniLocked();
            pthread_mutex_unlock(&s_locMutex);
            Log("Localization: Migrated legacy sppi_lang.ini -> %s", Localization_GetLanguageCode());
            return;
        }
    }

    // 3. Auto-detect Orbis OS language
    int detected = (int)DetectOrbisSystemLanguage();
    s_currentLanguage.store(detected, std::memory_order_relaxed);
    pthread_mutex_unlock(&s_locMutex);
    Log("Localization: Auto-detected system language: %d (%s)",
        detected, Localization_GetLanguageCode());
}

AppLanguage Localization_GetLanguage() {
    int idx = s_currentLanguage.load(std::memory_order_relaxed);
    if (idx < 0 || idx >= LANG_COUNT) idx = (int)AppLanguage::English;
    return (AppLanguage)idx;
}

void Localization_SetLanguage(AppLanguage lang) {
    int idx = (int)lang;
    if (idx >= 0 && idx < LANG_COUNT) {
        pthread_mutex_lock(&s_locMutex);
        s_currentLanguage.store(idx, std::memory_order_relaxed);
        PersistSettingsIniLocked();
        pthread_mutex_unlock(&s_locMutex);
        Log("Localization: Saved language preference: %s", s_langCodes[idx]);
    }
}

AppLanguage Localization_CycleLanguage() {
    pthread_mutex_lock(&s_locMutex);
    int next = (s_currentLanguage.load(std::memory_order_relaxed) + 1) % LANG_COUNT;
    s_currentLanguage.store(next, std::memory_order_relaxed);
    PersistSettingsIniLocked();
    pthread_mutex_unlock(&s_locMutex);
    Log("Localization: Saved language preference: %s", s_langCodes[next]);
    return (AppLanguage)next;
}

void Localization_GetSavedAppearance(int* outThemeIdx, int* outAccentIdx) {
    pthread_mutex_lock(&s_locMutex);
    if (outThemeIdx) *outThemeIdx = s_savedThemeIdx;
    if (outAccentIdx) *outAccentIdx = s_savedAccentIdx;
    pthread_mutex_unlock(&s_locMutex);
}

void Localization_SaveAppearance(int themeIdx, int accentIdx) {
#ifdef STORM_PRX_DAEMON
    (void)themeIdx;
    (void)accentIdx;
#else
    if (themeIdx < 0 || themeIdx >= STORM_THEME_COUNT) themeIdx = 2;
    if (accentIdx < 0 || accentIdx >= STORM_ACCENT_COUNT) accentIdx = 0;
    pthread_mutex_lock(&s_locMutex);
    s_savedThemeIdx = themeIdx;
    s_savedAccentIdx = accentIdx;
    PersistSettingsIniLocked();
    pthread_mutex_unlock(&s_locMutex);
    Log("Localization: Saved appearance theme=%s accent=%d",
        UiRenderer_GetThemeId(themeIdx), accentIdx);
#endif
}

const char* Loc(StringId id) {
    int langIdx = s_currentLanguage.load(std::memory_order_relaxed);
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
    int idx = s_currentLanguage.load(std::memory_order_relaxed);
    if (idx < 0 || idx >= LANG_COUNT) idx = (int)AppLanguage::English;
    return s_langCodes[idx];
}
