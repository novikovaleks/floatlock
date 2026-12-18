// floatlock — прототип разблокировки экрана «всплывающие цифры».
//
// Цифры 0–9 всплывают из глубины экрана в случайных местах, разного
// размера, и постепенно уходят обратно. Владелец нажимает цифры своего
// кода по порядку — там, где они успели всплыть.
//
// В окне два телефона с одним и тем же состоянием:
//   слева  — что видит владелец;
//   справа — что видит человек сбоку. В режиме гибридных цифр он видит
//            экран владельца издалека, то есть ложные цифры. В режиме
//            «экран только для владельца» видны лишь фон и касания пальца.

#include "raylib.h"
#include "rlgl.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace {

// ---------- Настройки ----------
constexpr int   kWindowW = 860;
constexpr int   kWindowH = 900;
constexpr float kPhoneW  = 360.0f;
constexpr float kPhoneH  = 760.0f;
constexpr float kPhoneY  = 80.0f;
constexpr float kBezel   = 10.0f;
constexpr float kScreenW = kPhoneW - 2 * kBezel;
constexpr float kScreenH = kPhoneH - 2 * kBezel;

constexpr float kSpawnEvery  = 0.22f;  // новая цифра каждые N секунд
constexpr float kRiseTime    = 0.45f;  // всплытие из глубины
constexpr float kHoldTime    = 2.00f;  // цифра на поверхности
constexpr float kFadeTime    = 0.70f;  // уход обратно в глубину
constexpr float kMinSize     = 26.0f;  // размер цифры в пикселях
constexpr float kMaxSize     = 70.0f;
constexpr float kBystanderDist = 1.00f; // человек сбоку стоит на этом расстоянии, м
constexpr float kDigitTop    = 210.0f; // область экрана, где всплывают цифры
constexpr float kDigitBottom = kScreenH - 70.0f;
constexpr float kDotStep     = 12.0f;  // шаг «жидких пикселей» фона
constexpr float kRowAngle    = -0.6f;  // ряды точек идут наискось, радианы (около 35°)
constexpr float kWaveAmp     = 6.0f;   // насколько волна изгибает ряд, px
constexpr float kWaveLen     = 120.0f; // длина волны вдоль ряда, px
constexpr float kWaveSpeed   = 1.3f;   // как быстро бежит волна
constexpr float kShakeTime   = 0.5f;   // тряска точек при неверном коде
constexpr float kRippleTime  = 0.6f;   // круги от касания пальца
constexpr float kPopTime     = 0.4f;   // нажатая цифра светится зелёным

// Гибридные цифры: мелкие детали настоящей цифры + размытая ложная цифра.
// Вблизи глаз различает мелкие детали и читает настоящую цифру. Издалека
// мелкие детали сливаются, и остаётся только размытая ложная цифра.
constexpr int   kTile    = 128;     // заготовка гибридной цифры, пиксели
constexpr float kGlyphPx = 100.0f;  // размер шрифта в заготовке
constexpr int   kHighR   = 1;       // размытие для «мелких деталей» настоящей цифры
constexpr int   kLowR    = 9;       // размытие ложной цифры
constexpr float kHyBase  = 0.06f;   // яркость диска под цифрой
constexpr float kHyHigh  = 1.80f;   // сила настоящей цифры
constexpr float kHyLow   = 1.20f;   // сила ложной цифры
constexpr float kEyeDist = 0.35f;   // с какого расстояния на экран смотрит владелец, м
constexpr float kHybridMinSize = 40.0f;  // мельче деталям настоящей цифры не хватает пикселей

const char* const kDefaultPin = "314159";

const Color kBackground  = {14, 14, 18, 255};
const Color kPhoneBody   = {30, 30, 36, 255};
const Color kPhoneEdge   = {70, 70, 82, 255};
const Color kScreenColor = {6, 10, 18, 255};
const Color kDotRed      = {225, 50, 30, 255};   // точки фона: во впадине волны
const Color kDotOrange   = {255, 130, 25, 255};  // на склоне
const Color kDotYellow   = {255, 215, 60, 255};  // на гребне
const Color kLiquidSide  = {120, 120, 130, 255};
const Color kGlow        = {255, 150, 50, 255};
const Color kDigitColor  = {250, 248, 245, 255};
const Color kTextDim     = {150, 155, 170, 255};
const Color kWrong       = {255, 90, 90, 255};
const Color kTouch       = {255, 255, 255, 255};
const Color kPressed     = {52, 210, 123, 255};

enum class Style { A, B };          // два вида корпуса телефона
enum class Mode { Locked, Unlocked };

// ---------- Языки ----------
// Все надписи программы на одном языке.
struct Texts {
    const char* code;        // en, nl, de, fr, ru — для --lang
    const char* ownerTitle;
    const char* ownerSub;
    const char* sideTitle;
    const char* sideSub;
    const char* enterCode;
    const char* unlocked;
    const char* tapToLock;
    const char* sideLine1;
    const char* sideLine2;
    const char* help;
    const char* demoCode;    // текст перед демо-кодом
    const char* ownCode;     // текст после демо-кода
    const char* customPin;
    const char* sideSubHybrid;  // printf-формат, %.1f — расстояние в метрах
};

const Texts kTexts[] = {
    {"en", "You (owner)", "you see the digits",
     "Someone beside you", "sees only your finger touches",
     "Enter code", "Unlocked", "tap to lock",
     "screen visible to the owner only", "from here only touches show",
     "Click — tap a digit · S — style · L — language · H — screen mode · +/- — distance · Esc — quit",
     "Demo code: ", "your own: ./floatlock 2580", "Code set at launch",
     "sees the same screen from %.1f m"},
    {"nl", "Jij (eigenaar)", "jij ziet de cijfers",
     "Iemand naast je", "ziet alleen je vingertikken",
     "Voer code in", "Ontgrendeld", "tik om te vergrendelen",
     "scherm alleen zichtbaar voor de eigenaar", "hiervandaan zie je alleen tikken",
     "Klik — tik een cijfer · S — stijl · L — taal · H — schermmodus · +/- — afstand · Esc — afsluiten",
     "Democode: ", "eigen code: ./floatlock 2580", "Code ingesteld bij het starten",
     "ziet hetzelfde scherm van %.1f m"},
    {"de", "Du (Besitzer)", "du siehst die Ziffern",
     "Jemand neben dir", "sieht nur die Berührungen deines Fingers",
     "Code eingeben", "Entsperrt", "tippen zum Sperren",
     "Bildschirm nur für den Besitzer sichtbar", "von hier sieht man nur Berührungen",
     "Klick — Ziffer antippen · S — Stil · L — Sprache · H — Bildschirmmodus · +/- — Abstand · Esc — beenden",
     "Demo-Code: ", "eigener Code: ./floatlock 2580", "Code beim Start festgelegt",
     "sieht denselben Bildschirm aus %.1f m"},
    {"fr", "Vous (propriétaire)", "vous voyez les chiffres",
     "Quelqu’un à côté", "ne voit que les touches du doigt",
     "Saisissez le code", "Déverrouillé", "touchez pour verrouiller",
     "écran visible par le propriétaire seul", "d’ici, on ne voit que les touches",
     "Clic — toucher un chiffre · S — style · L — langue · H — mode d’écran · +/- — distance · Échap — quitter",
     "Code de démo : ", "le vôtre : ./floatlock 2580", "Code défini au lancement",
     "voit le même écran à %.1f m"},
    {"ru", "Ты — владелец", "видишь цифры",
     "Человек сбоку", "видит только касания пальца",
     "Введите код", "Разблокировано", "нажми, чтобы заблокировать",
     "экран виден только владельцу", "отсюда видно только касания",
     "Клик — нажать цифру · S — корпус · L — язык · H — режим экрана · +/- — расстояние · Esc — выход",
     "Демо-код: ", "свой код: ./floatlock 2580", "Код задан при запуске",
     "видит тот же экран с %.1f м"},
};
constexpr int kLangCount = sizeof kTexts / sizeof kTexts[0];

// Одна всплывающая цифра.
struct FloatingDigit {
    int     digit = 0;
    int     decoy = 0;   // ложная цифра: её видно издалека
    Vector2 pos{};       // центр, в координатах экрана телефона
    float   size = 0.0f;
    float   age = 0.0f;  // сколько секунд прошло с появления
    float   hit = -1.0f; // сколько секунд прошло с нажатия; < 0 — не нажата
    float   hitSize = 0.0f;  // размер в момент нажатия

    bool pressed() const { return hit >= 0.0f; }

    bool dead() const {
        if (pressed()) return hit >= kPopTime;  // нажатая живёт до конца вспышки
        return age >= kRiseTime + kHoldTime + kFadeTime;
    }

    // 0 — цифра в глубине, 1 — на поверхности.
    float visibility() const {
        if (age < kRiseTime) return age / kRiseTime;
        if (age < kRiseTime + kHoldTime) return 1.0f;
        float t = (age - kRiseTime - kHoldTime) / kFadeTime;
        return std::max(0.0f, 1.0f - t);
    }

    // Размер, с которым цифра нарисована сейчас: всплывая, она растёт.
    float drawnSize() const {
        float v = visibility();
        float e = v * v * (3.0f - 2.0f * v);  // плавное начало и конец
        return size * (0.55f + 0.45f * e);
    }
};

// Круг на месте касания пальца.
struct Ripple {
    Vector2 pos{};
    float   age = 0.0f;
};

struct App {
    std::string pin = kDefaultPin;
    bool        customPin = false;
    std::string entered;                 // что уже нажато
    std::vector<FloatingDigit> digits;
    std::vector<Ripple> ripples;
    std::vector<int> bag;                // перемешанные 0–9, см. NextDigit
    std::mt19937 rng{std::random_device{}()};
    float spawnTimer = 0.0f;
    float shake = 0.0f;                  // > 0 — неверный код, точки трясутся
    float unlockIn = 0.0f;               // > 0 — код верный, ждём конца вспышки
    float time = 0.0f;
    Mode  mode = Mode::Locked;
    Style style = Style::A;
    int   lang = 0;                      // индекс в kTexts, 0 — английский
    bool  hybrid = true;                 // true — гибридные цифры, false — экран только для владельца
    float distance = kBystanderDist;     // где стоит человек сбоку, м
    Font  uiFont{};
    Font  digitFont{};
    Font  glyphFont{};                   // жирные цифры для гибридных заготовок
};

// ---------- Вспомогательные функции ----------

const Texts& Tr(const App& app) { return kTexts[app.lang]; }

float RandomFloat(App& app, float lo, float hi) {
    return std::uniform_real_distribution<float>(lo, hi)(app.rng);
}

float PhoneRadius(Style s) { return s == Style::A ? 48.0f : 30.0f; }
float ScreenRadius(Style s) { return PhoneRadius(s) - kBezel; }

Rectangle ScreenRect(Rectangle phone) {
    return {phone.x + kBezel, phone.y + kBezel, kScreenW, kScreenH};
}

float Roundness(Rectangle r, float radius) {
    return 2.0f * radius / std::min(r.width, r.height);
}

void DrawRoundRect(Rectangle r, float radius, Color c) {
    DrawRectangleRounded(r, Roundness(r, radius), 16, c);
}

// Лежит ли точка p внутри прямоугольника w×h со скруглёнными углами радиуса r.
bool InsideRounded(Vector2 p, float w, float h, float r) {
    float cx = std::clamp(p.x, r, w - r);
    float cy = std::clamp(p.y, r, h - r);
    float dx = p.x - cx, dy = p.y - cy;
    return dx * dx + dy * dy <= r * r;
}

void DrawTextCentered(Font font, const char* text, Vector2 center, float size, Color color) {
    Vector2 m = MeasureTextEx(font, text, size, 1.0f);
    DrawTextEx(font, text, {center.x - m.x / 2, center.y - m.y / 2}, size, 1.0f, color);
}

std::string ClockText() {
    char buf[8];
    std::time_t now = std::time(nullptr);
    std::strftime(buf, sizeof buf, "%H:%M", std::localtime(&now));
    return buf;
}

Font LoadFontWith(const std::vector<int>& codepoints, int size, bool bold = false) {
    const char* regular[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
    };
    const char* heavy[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
    };
    for (const char* path : bold ? heavy : regular) {
        if (!FileExists(path)) continue;
        std::vector<int> cps = codepoints;
        Font f = LoadFontEx(path, size, cps.data(), (int)cps.size());
        GenTextureMipmaps(&f.texture);
        SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
        return f;
    }
    return GetFontDefault();  // без кириллицы, но программа работает
}

// ---------- Логика ----------

// Пары, где одна цифра «вписана» в другую (3 и 8, 1 и 4), путают даже владельца:
// размытая ложная цифра дорисовывает недостающие штрихи. Поэтому ложную цифру
// берём из kDecoys цифр, меньше всего похожих на настоящую (см. BuildDecoyTable).
constexpr int kDecoys = 4;
int  gDecoys[10][kDecoys];
bool gDecoysReady = false;

// Следующая цифра для всплытия. Цифры берутся из перемешанного «мешка»
// 0–9: за каждые 10 появлений всплывает каждая цифра, и ждать нужную
// долго не приходится. При этом порядок случайный и ничего не выдаёт.
int NextDigit(App& app) {
    if (app.bag.empty()) {
        for (int d = 0; d < 10; ++d) app.bag.push_back(d);
        std::shuffle(app.bag.begin(), app.bag.end(), app.rng);
    }
    int d = app.bag.back();
    app.bag.pop_back();
    return d;
}

void SpawnDigit(App& app) {
    FloatingDigit fd;
    fd.digit = NextDigit(app);
    if (gDecoysReady)
        fd.decoy = gDecoys[fd.digit][app.rng() % kDecoys];
    else
        fd.decoy = (fd.digit + 1 + (int)(app.rng() % 9)) % 10;  // таблицы нет: любая другая
    fd.size = RandomFloat(app, kMinSize, kMaxSize);
    float half = fd.size * 0.6f;
    // Несколько попыток найти место, где цифра не налезает на соседние.
    for (int attempt = 0; attempt < 16; ++attempt) {
        fd.pos = {RandomFloat(app, 20.0f + half, kScreenW - 20.0f - half),
                  RandomFloat(app, kDigitTop + half, kDigitBottom - half)};
        bool free = true;
        for (const auto& other : app.digits) {
            float minDist = (fd.size + other.size) * 0.55f;
            float dx = fd.pos.x - other.pos.x, dy = fd.pos.y - other.pos.y;
            if (dx * dx + dy * dy < minDist * minDist) { free = false; break; }
        }
        if (free) break;
    }
    app.digits.push_back(fd);
}

// Касание экрана владельца в точке local (координаты экрана телефона).
void Tap(App& app, Vector2 local) {
    app.ripples.push_back({local});

    if (app.mode == Mode::Unlocked) {  // на главном экране касание блокирует
        app.mode = Mode::Locked;
        app.entered.clear();
        return;
    }
    if (app.shake > 0.0f || app.unlockIn > 0.0f) return;

    // Ищем цифру под пальцем. Если цифры перекрываются, засчитываем ту,
    // к центру которой палец ближе (с поправкой на размер цифры).
    int best = -1;
    float bestDist = 1.0f;  // 1 — край зоны нажатия, 0 — центр цифры
    for (int i = 0; i < (int)app.digits.size(); ++i) {
        const FloatingDigit& fd = app.digits[i];
        if (fd.pressed() || fd.visibility() < 0.3f) continue;  // нажата, в глубине или ушла
        float r = (app.hybrid ? std::max(fd.size, kHybridMinSize) : fd.drawnSize()) * 0.6f;
        float dx = local.x - fd.pos.x, dy = local.y - fd.pos.y;
        float dist = (dx * dx + dy * dy) / (r * r);
        if (dist <= bestDist) {
            best = i;
            bestDist = dist;
        }
    }
    if (best < 0) return;

    FloatingDigit& hitDigit = app.digits[best];
    app.entered.push_back(char('0' + hitDigit.digit));
    hitDigit.hitSize = app.hybrid ? std::max(hitDigit.size, kHybridMinSize) : hitDigit.drawnSize();
    hitDigit.hit = 0.0f;  // цифра вспыхнет зелёным и исчезнет

    // Проверяем только когда набраны все цифры, чтобы не подсказывать,
    // на какой цифре ошибка.
    if (app.entered.size() == app.pin.size()) {
        if (app.entered == app.pin) {
            app.unlockIn = kPopTime;  // разблокируем после вспышки
        } else {
            app.shake = kShakeTime;  // точки очистятся после тряски
        }
    }
}

void Update(App& app, float dt) {
    app.time += dt;

    for (auto& fd : app.digits) {
        fd.age += dt;
        if (fd.pressed()) fd.hit += dt;
    }
    app.digits.erase(std::remove_if(app.digits.begin(), app.digits.end(),
                                    [](const FloatingDigit& fd) { return fd.dead(); }),
                     app.digits.end());

    for (auto& r : app.ripples) r.age += dt;
    app.ripples.erase(std::remove_if(app.ripples.begin(), app.ripples.end(),
                                     [](const Ripple& r) { return r.age > kRippleTime; }),
                      app.ripples.end());

    if (app.shake > 0.0f) {
        app.shake -= dt;
        if (app.shake <= 0.0f) {
            app.shake = 0.0f;
            app.entered.clear();
        }
    }

    if (app.unlockIn > 0.0f) {
        app.unlockIn -= dt;
        if (app.unlockIn <= 0.0f) {
            app.unlockIn = 0.0f;
            app.mode = Mode::Unlocked;
            app.entered.clear();
            app.digits.clear();
        }
    }

    if (app.mode == Mode::Locked) {
        app.spawnTimer += dt;
        while (app.spawnTimer >= kSpawnEvery) {
            app.spawnTimer -= kSpawnEvery;
            SpawnDigit(app);
        }
    }
}

// ---------- Рисование ----------

// Цвет точки по месту на волне: 0 — впадина (красный), 1 — гребень (жёлтый).
Color WarmDot(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.5f ? ColorLerp(kDotRed, kDotOrange, t * 2.0f)
                    : ColorLerp(kDotOrange, kDotYellow, t * 2.0f - 1.0f);
}

// «Жидкие пиксели»: каждая точка как будто на ножке и ходит вверх-вниз.
// Точки стоят рядами наискось, и по рядам бежит волна. Она изгибает ряды
// и красит точки: во впадине красные, на склоне оранжевые, на гребне жёлтые.
// Высоту точки задают ещё и бегущие волны h; у владельца всплывающие цифры
// приподнимают точки вокруг себя.
void DrawLiquid(const App& app, Rectangle s, float radius, bool owner) {
    const float ca = std::cos(kRowAngle), sa = std::sin(kRowAngle);
    const float cx = s.width / 2, cy = s.height / 2;
    const float reach = 0.5f * std::hypot(s.width, s.height) + kWaveAmp;  // экран в осях рядов
    const float k = 2.0f * PI / kWaveLen;
    // u — вдоль ряда, v — поперёк рядов.
    for (float v = -reach; v < reach; v += kDotStep) {
        for (float u = -reach; u < reach; u += kDotStep) {
            float wave = std::sin(u * k + v * 0.05f - app.time * kWaveSpeed);
            float across = v + kWaveAmp * wave;
            float x = cx + u * ca - across * sa;
            float y = cy + u * sa + across * ca;
            if (x < 2 || y < 2 || x > s.width - 2 || y > s.height - 2) continue;
            if (!InsideRounded({x, y}, s.width, s.height, radius)) continue;

            float h = 0.5f * std::sin(x * 0.045f + app.time * 1.7f) *
                          std::cos(y * 0.031f - app.time * 1.2f) +
                      0.3f * std::sin((x + y) * 0.021f + app.time * 2.3f);

            float lift = 0.0f;
            if (owner && app.mode == Mode::Locked) {
                for (const auto& fd : app.digits) {
                    float dx = x - fd.pos.x, dy = y - fd.pos.y;
                    float r = fd.size * 0.9f;
                    float d2 = (dx * dx + dy * dy) / (r * r);
                    float v = fd.pressed() ? 1.0f - fd.hit / kPopTime : fd.visibility();
                    if (d2 < 4.0f) lift += v * std::exp(-d2);
                }
                lift = std::min(lift, 1.5f);
            }

            // На гребне волны точка чуть ярче и крупнее.
            float bright = owner ? 0.30f + 0.08f * h + 0.05f * wave + 0.35f * lift
                                 : 0.14f + 0.05f * h;
            float dot = 1.6f + 0.5f * h + 0.2f * wave + 1.2f * lift;
            Color c = owner ? WarmDot(0.5f + 0.5f * wave + 0.4f * lift) : kLiquidSide;
            DrawCircleV({s.x + x, s.y + y}, dot, Fade(c, std::clamp(bright, 0.0f, 1.0f)));
        }
    }
}

// ---------- Гибридные цифры ----------

using Plane = std::vector<float>;  // kTile×kTile яркостей: 0 — фон, 1 — штрих

// Цифра digit белым по чёрному, по центру заготовки.
Plane GlyphPlane(Font font, int digit) {
    char txt[2] = {char('0' + digit), 0};
    Image ink = ImageTextEx(font, txt, kGlyphPx, 0.0f, WHITE);
    ImageCrop(&ink, GetImageAlphaBorder(ink, 0.05f));  // только сама цифра, без полей
    Image canvas = GenImageColor(kTile, kTile, BLACK);
    ImageDraw(&canvas, ink, {0, 0, (float)ink.width, (float)ink.height},
              {(kTile - ink.width) / 2.0f, (kTile - ink.height) / 2.0f,
               (float)ink.width, (float)ink.height}, WHITE);
    Color* px = LoadImageColors(canvas);
    Plane out(kTile * kTile);
    for (int i = 0; i < kTile * kTile; ++i) out[i] = px[i].r / 255.0f;
    UnloadImageColors(px);
    UnloadImage(canvas);
    UnloadImage(ink);
    return out;
}

// Скользящее среднее по окну 2r+1 вдоль строк (step 1) или столбцов (step kTile).
void BoxLine(const Plane& src, Plane& dst, int r, int step, int stride) {
    for (int line = 0; line < kTile; ++line) {
        int o = line * stride;
        float acc = 0.0f;
        for (int i = 0; i <= r && i < kTile; ++i) acc += src[o + i * step];
        for (int i = 0; i < kTile; ++i) {
            dst[o + i * step] = acc / (2 * r + 1);
            if (i + r + 1 < kTile) acc += src[o + (i + r + 1) * step];
            if (i - r >= 0) acc -= src[o + (i - r) * step];
        }
    }
}

// Размытие: три прохода среднего по строкам и столбцам ≈ гауссово размытие.
Plane Blur(Plane a, int r) {
    Plane b(a.size());
    for (int pass = 0; pass < 3; ++pass) {
        BoxLine(a, b, r, 1, kTile);
        BoxLine(b, a, r, kTile, 1);
    }
    return a;
}

Plane gGlyphs[10];
std::map<int, Texture2D> gTiles;  // ключ: настоящая * 10 + ложная

// Для каждой цифры — kDecoys цифр, меньше всего похожих на неё по начертанию.
void BuildDecoyTable() {
    Plane soft[10];
    for (int d = 0; d < 10; ++d) soft[d] = Blur(gGlyphs[d], 3);
    auto dot = [](const Plane& a, const Plane& b) {
        double sum = 0.0;
        for (size_t i = 0; i < a.size(); ++i) sum += a[i] * b[i];
        return sum;
    };
    for (int a = 0; a < 10; ++a) {
        std::vector<std::pair<double, int>> sims;
        for (int b = 0; b < 10; ++b)
            if (b != a)
                // Какая доля меньшей цифры лежит на штрихах большей: 1 — целиком внутри.
                sims.push_back({dot(soft[a], soft[b]) /
                                    std::min(dot(soft[a], soft[a]), dot(soft[b], soft[b])), b});
        std::sort(sims.begin(), sims.end());
        for (int k = 0; k < kDecoys; ++k) gDecoys[a][k] = sims[k].second;
    }
    gDecoysReady = true;
}

// Заготовка: белый диск, в котором мелкие детали настоящей цифры real
// лежат поверх размытой ложной цифры decoy.
Texture2D HybridTile(Font font, int real, int decoy) {
    int key = real * 10 + decoy;
    auto it = gTiles.find(key);
    if (it != gTiles.end()) return it->second;
    for (int d : {real, decoy})
        if (gGlyphs[d].empty()) gGlyphs[d] = GlyphPlane(font, d);

    const Plane& A = gGlyphs[real];
    Plane lowA = Blur(A, kHighR), lowB = Blur(gGlyphs[decoy], kLowR);
    std::vector<Color> px(kTile * kTile);
    float R = kTile * 0.48f;
    for (int y = 0; y < kTile; ++y) {
        for (int x = 0; x < kTile; ++x) {
            int i = y * kTile + x;
            float edge = std::hypot(x + 0.5f - kTile / 2.0f, y + 0.5f - kTile / 2.0f) / R;
            float mask = std::clamp((1.0f - edge) / 0.25f, 0.0f, 1.0f);  // мягкий край диска
            float l = kHyBase + kHyLow * lowB[i] + kHyHigh * (A[i] - lowA[i]);
            px[i] = {kDigitColor.r, kDigitColor.g, kDigitColor.b, (unsigned char)(255.0f * mask * std::clamp(l, 0.0f, 1.0f))};
        }
    }
    Image img = {px.data(), kTile, kTile, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture2D tex = LoadTextureFromImage(img);
    GenTextureMipmaps(&tex);
    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    gTiles[key] = tex;
    return tex;
}

void DrawDigits(const App& app, Rectangle s) {
    for (const auto& fd : app.digits) {
        char txt[2] = {char('0' + fd.digit), 0};
        if (app.hybrid) {  // гибридная цифра; нажатая — зелёная вспышка
            float p = fd.pressed() ? fd.hit / kPopTime : 0.0f;
            // Гибридная цифра не растёт: в уменьшенной пропадают детали настоящей
            // цифры, и даже владелец увидел бы ложную.
            float size = fd.pressed() ? fd.hitSize * (1.0f + 0.25f * p) : std::max(fd.size, kHybridMinSize);
            float D = kTile * size / kGlyphPx;
            float v = fd.visibility();
            float alpha = fd.pressed() ? 1.0f - p : v * v * (3.0f - 2.0f * v);
            Texture2D tile = HybridTile(app.glyphFont, fd.digit, fd.decoy);
            DrawTexturePro(tile, {0, 0, (float)kTile, (float)kTile},
                           {s.x + fd.pos.x - D / 2, s.y + fd.pos.y - D / 2, D, D}, {0, 0}, 0.0f,
                           Fade(fd.pressed() ? kPressed : WHITE, alpha));
            continue;
        }
        if (fd.pressed()) {  // нажатая цифра: зелёная вспышка, растёт и гаснет
            float p = fd.hit / kPopTime;
            float size = fd.hitSize * (1.0f + 0.25f * p);
            Vector2 c = {s.x + fd.pos.x, s.y + fd.pos.y};
            DrawCircleV(c, size * 0.8f, Fade(kPressed, 0.35f * (1.0f - p)));
            DrawTextCentered(app.digitFont, txt, c, size, Fade(kPressed, 1.0f - p));
            continue;
        }
        float v = fd.visibility();
        float e = v * v * (3.0f - 2.0f * v);  // плавное начало и конец
        float size = fd.drawnSize();
        Vector2 c = {s.x + fd.pos.x, s.y + fd.pos.y};
        DrawCircleV(c, size * 0.75f, Fade(kGlow, 0.12f * e));
        DrawTextCentered(app.digitFont, txt, c, size, Fade(kDigitColor, e));
    }
}

void DrawRipples(const App& app, Rectangle s, Color color) {
    for (const auto& r : app.ripples) {
        float t = r.age / kRippleTime;
        Vector2 c = {s.x + r.pos.x, s.y + r.pos.y};
        float rad = 6.0f + 26.0f * t;
        DrawRing(c, rad - 2.0f, rad, 0.0f, 360.0f, 32, Fade(color, 1.0f - t));
        DrawCircleV(c, 5.0f * (1.0f - t), Fade(color, 0.6f * (1.0f - t)));
    }
}

void DrawStatusBar(const App& app, Rectangle s) {
    std::string clock = ClockText();
    DrawTextEx(app.uiFont, clock.c_str(), {s.x + 30, s.y + 12}, 16, 1.0f, RAYWHITE);
    float bx = s.x + s.width - 54, by = s.y + 16;
    DrawRectangleLinesEx({bx, by, 22, 11}, 1.0f, RAYWHITE);
    DrawRectangleRec({bx + 22, by + 3, 2, 5}, RAYWHITE);
    DrawRectangleRec({bx + 2, by + 2, 14, 7}, RAYWHITE);
}

void DrawLockScreen(const App& app, Rectangle s) {
    float cx = s.x + s.width / 2;
    std::string clock = ClockText();
    DrawTextCentered(app.uiFont, clock.c_str(), {cx, s.y + 95}, 64, RAYWHITE);
    DrawTextCentered(app.uiFont, Tr(app).enterCode, {cx, s.y + 148}, 18, kTextDim);

    // Точки кода: сколько цифр уже нажато (но не какие).
    float shakeX = 0.0f;
    if (app.shake > 0.0f)
        shakeX = std::sin(app.shake * 60.0f) * 10.0f * (app.shake / kShakeTime);
    int n = (int)app.pin.size();
    float gap = 22.0f;
    float x0 = cx - gap * (n - 1) / 2 + shakeX;
    Color col = app.shake > 0.0f ? kWrong : RAYWHITE;
    for (int i = 0; i < n; ++i) {
        Vector2 c = {x0 + i * gap, s.y + 180};
        if (i < (int)app.entered.size())
            DrawCircleV(c, 6.0f, col);
        else
            DrawRing(c, 5.0f, 6.5f, 0.0f, 360.0f, 24, Fade(col, 0.6f));
    }

    DrawDigits(app, s);
}

void DrawHomeScreen(const App& app, Rectangle s) {
    float cx = s.x + s.width / 2;
    DrawTextCentered(app.uiFont, Tr(app).unlocked, {cx, s.y + 80}, 22, RAYWHITE);

    const Color palette[] = {
        {231, 76, 60, 255},  {46, 204, 113, 255}, {52, 152, 219, 255},
        {241, 196, 15, 255}, {155, 89, 182, 255}, {26, 188, 156, 255},
        {230, 126, 34, 255}, {236, 240, 241, 255},
    };
    const int cols = 4, rows = 5;
    const float icon = 58.0f, gap = 18.0f;
    float gridW = cols * icon + (cols - 1) * gap;
    float x0 = s.x + (s.width - gridW) / 2, y0 = s.y + 130;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c)
            DrawRoundRect({x0 + c * (icon + gap), y0 + r * (icon + gap + 14), icon, icon},
                          14.0f, palette[(r * cols + c) % 8]);

    DrawTextCentered(app.uiFont, Tr(app).tapToLock, {cx, s.y + s.height - 60}, 15, kTextDim);
}

void DrawObserverScreen(const App& app, Rectangle s) {
    float cx = s.x + s.width / 2, cy = s.y + s.height / 2;
    DrawTextCentered(app.uiFont, Tr(app).sideLine1, {cx, cy - 12}, 15, Fade(kTextDim, 0.6f));
    DrawTextCentered(app.uiFont, Tr(app).sideLine2, {cx, cy + 12}, 15, Fade(kTextDim, 0.6f));
}

// Детали корпуса: вырез под камеру и полоска/кнопки внизу.
void DrawStyleDetails(Style style, Rectangle s, bool owner) {
    float cx = s.x + s.width / 2;
    Color line = owner ? Fade(RAYWHITE, 0.6f) : Fade(kTextDim, 0.4f);
    if (style == Style::A) {
        DrawRoundRect({cx - 50, s.y + 10, 100, 28}, 14.0f, BLACK);
        DrawRoundRect({cx - 60, s.y + s.height - 14, 120, 5}, 2.5f, line);
    } else {
        DrawCircleV({cx, s.y + 20}, 8.0f, BLACK);
        float y = s.y + s.height - 24;
        DrawTriangleLines({cx - 84, y}, {cx - 72, y + 7}, {cx - 72, y - 7}, line);
        DrawRing({cx, y}, 6.0f, 7.5f, 0.0f, 360.0f, 24, line);
        DrawRectangleLinesEx({cx + 66, y - 6, 12, 12}, 1.5f, line);
    }
}

// Всё, что показывает экран s (без корпуса).
void DrawScreen(const App& app, Rectangle s, float radius, bool owner) {
    DrawLiquid(app, s, radius, owner);
    if (owner) {
        DrawStatusBar(app, s);
        if (app.mode == Mode::Locked)
            DrawLockScreen(app, s);
        else
            DrawHomeScreen(app, s);
        DrawRipples(app, s, Fade(RAYWHITE, 0.35f));
    } else {
        DrawObserverScreen(app, s);
        DrawRipples(app, s, kTouch);
    }
}

// Вид издалека. Экран владельца рисуется в текстуру и уменьшается по половине
// (так соседние пиксели честно усредняются), пока не станет в distance/kEyeDist
// раз меньше: детали мельче глаза пропадают. Потом картинку растягивают обратно.
struct FarView {
    std::vector<RenderTexture2D> levels;  // levels[0] — экран владельца целиком
    int targetW = 0, targetH = 0;
};

void PrepareFarView(FarView& fv, float factor) {
    int tw = std::max(4, (int)std::lround(kScreenW / factor));
    int th = std::max(4, (int)std::lround(kScreenH / factor));
    if (!fv.levels.empty() && tw == fv.targetW && th == fv.targetH) return;
    for (auto& rt : fv.levels) UnloadRenderTexture(rt);
    fv.levels.clear();
    int w = (int)kScreenW, h = (int)kScreenH;
    fv.levels.push_back(LoadRenderTexture(w, h));
    while (w != tw || h != th) {
        w = std::max(tw, w / 2);
        h = std::max(th, h / 2);
        fv.levels.push_back(LoadRenderTexture(w, h));
    }
    for (auto& rt : fv.levels) SetTextureFilter(rt.texture, TEXTURE_FILTER_BILINEAR);
    fv.targetW = tw;
    fv.targetH = th;
}

void RenderFarView(const App& app, FarView& fv) {
    PrepareFarView(fv, std::max(1.0f, app.distance / kEyeDist));

    // Полупрозрачное рисование не должно делать саму текстуру прозрачной.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE,
                              RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    BeginTextureMode(fv.levels[0]);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    ClearBackground(kScreenColor);
    DrawScreen(app, {0, 0, kScreenW, kScreenH}, ScreenRadius(app.style), true);
    EndBlendMode();
    EndTextureMode();

    // Текстуры рисуются с отрицательной высотой: в памяти они перевёрнуты.
    for (size_t i = 1; i < fv.levels.size(); ++i) {
        const Texture2D& src = fv.levels[i - 1].texture;
        const Texture2D& dst = fv.levels[i].texture;
        BeginTextureMode(fv.levels[i]);
        ClearBackground(BLANK);
        DrawTexturePro(src, {0, 0, (float)src.width, -(float)src.height},
                       {0, 0, (float)dst.width, (float)dst.height}, {0, 0}, 0.0f, WHITE);
        EndTextureMode();
    }
}

// Прямоугольная картинка лежит на экране со скруглёнными углами:
// закрашиваем углы цветом корпуса.
void MaskCorners(Rectangle s, float r) {
    BeginScissorMode((int)s.x, (int)s.y, (int)s.width, (int)s.height);
    const Vector2 centers[4] = {{s.x + r, s.y + r},
                                {s.x + s.width - r, s.y + r},
                                {s.x + s.width - r, s.y + s.height - r},
                                {s.x + r, s.y + s.height - r}};
    const float starts[4] = {180.0f, 270.0f, 0.0f, 90.0f};
    for (int i = 0; i < 4; ++i)
        DrawRing(centers[i], r, r * 1.5f, starts[i], starts[i] + 90.0f, 16, kPhoneBody);
    EndScissorMode();
}

void DrawPhone(const App& app, Rectangle phone, bool owner, const FarView& far) {
    float pr = PhoneRadius(app.style);
    DrawRoundRect(phone, pr, kPhoneBody);
    DrawRectangleRoundedLinesEx(phone, Roundness(phone, pr), 16, 2.0f, kPhoneEdge);

    Rectangle s = ScreenRect(phone);
    float sr = ScreenRadius(app.style);
    DrawRoundRect(s, sr, kScreenColor);

    bool farView = !owner && app.hybrid && !far.levels.empty();
    BeginScissorMode((int)s.x, (int)s.y, (int)s.width, (int)s.height);
    if (farView) {
        const Texture2D& small = far.levels.back().texture;
        DrawTexturePro(small, {0, 0, (float)small.width, -(float)small.height}, s, {0, 0}, 0.0f, WHITE);
        DrawRipples(app, s, kTouch);  // палец виден чётко: он ближе к наблюдателю
    } else {
        DrawScreen(app, s, sr, owner);
    }
    EndScissorMode();
    if (farView) MaskCorners(s, sr);

    DrawStyleDetails(app.style, s, owner);
}

// Текст по центру; если не помещается в maxWidth, шрифт уменьшается.
void DrawTextFit(Font font, const char* text, Vector2 center, float size, float maxWidth, Color color) {
    float w = MeasureTextEx(font, text, size, 1.0f).x;
    if (w > maxWidth) size *= maxWidth / w;
    DrawTextCentered(font, text, center, size, color);
}

// Демо для записи (--record): «палец» сам набирает код. Он нажимает центр
// нужной цифры, когда та полностью всплыла, и не чаще раза в kGhostPause.
constexpr float kGhostStart = 1.2f;  // сначала даём экрану наполниться цифрами
constexpr float kGhostPause = 0.5f;

void GhostFinger(App& app, float& nextTap) {
    if (app.mode != Mode::Locked || app.shake > 0.0f || app.unlockIn > 0.0f) return;
    if (app.time < nextTap) return;
    char want = app.pin[app.entered.size()];
    for (const auto& fd : app.digits) {
        if (fd.pressed() || char('0' + fd.digit) != want || fd.visibility() < 1.0f) continue;
        Vector2 at = fd.pos;
        Tap(app, at);
        nextTap = app.time + kGhostPause;
        return;
    }
}

}  // namespace

int main(int argc, char** argv) {
    App app;
    const char* screenshotPath = nullptr;  // --screenshot файл.png: снимок и выход
    const char* recordDir = nullptr;       // --record папка: кадры демо для GIF и выход

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--screenshot" && i + 1 < argc) {
            screenshotPath = argv[++i];
            continue;
        }
        if (arg == "--record" && i + 1 < argc) {
            recordDir = argv[++i];
            continue;
        }
        if (arg == "--private") {
            app.hybrid = false;
            continue;
        }
        if (arg == "--dist" && i + 1 < argc) {
            app.distance = std::clamp((float)std::atof(argv[++i]), 0.5f, 3.0f);
            continue;
        }
        if (arg == "--lang" && i + 1 < argc) {
            std::string code = argv[++i];
            int found = -1;
            for (int l = 0; l < kLangCount; ++l)
                if (code == kTexts[l].code) found = l;
            if (found < 0) {
                std::printf("Unknown language '%s'. Available: en nl de fr ru\n", code.c_str());
                return 1;
            }
            app.lang = found;
            continue;
        }
        bool ok = arg.size() >= 4 && arg.size() <= 8 &&
                  std::all_of(arg.begin(), arg.end(),
                              [](unsigned char c) { return std::isdigit(c); });
        if (!ok) {
            std::printf("The code must be 4–8 digits, e.g.: ./floatlock 2580\n"
                        "Options: --lang en|nl|de|fr|ru  --private  --dist 0.5..3  --record DIR\n");
            return 1;
        }
        app.pin = arg;
        app.customPin = true;
    }

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(kWindowW, kWindowH, "floatlock");
    SetTargetFPS(60);

    std::vector<int> uiCodepoints;
    for (int c = 32; c < 127; ++c) uiCodepoints.push_back(c);
    for (int c = 0xA0; c <= 0x17F; ++c) uiCodepoints.push_back(c);   // буквы с ударениями: é ü ö ß …
    for (int c = 0x410; c <= 0x44F; ++c) uiCodepoints.push_back(c);  // А–я
    for (int c : {0x401, 0x451, 0x2013, 0x2014, 0x2019}) uiCodepoints.push_back(c);  // Ё ё – — ’
    app.uiFont = LoadFontWith(uiCodepoints, 64);
    app.digitFont = LoadFontWith({'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'}, 96);
    app.glyphFont = LoadFontWith({'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'}, 100, true);
    for (int d = 0; d < 10; ++d) gGlyphs[d] = GlyphPlane(app.glyphFont, d);
    BuildDecoyTable();
    if (std::getenv("FLOATLOCK_DEBUG"))
        for (int d = 0; d < 10; ++d)
            std::printf("decoys %d: %d %d %d %d\n", d, gDecoys[d][0], gDecoys[d][1], gDecoys[d][2], gDecoys[d][3]);
    FarView far;

    const Rectangle ownerPhone = {40, kPhoneY, kPhoneW, kPhoneH};
    const Rectangle observerPhone = {kWindowW - 40 - kPhoneW, kPhoneY, kPhoneW, kPhoneH};

    // Запись: 20 кадров в секунду, с «призрачным пальцем», до 1,4 с после разблокировки.
    constexpr float kRecordStep = 1.0f / 20.0f;
    float nextTap = kGhostStart, unlockedAt = -1.0f;
    if (recordDir && MakeDirectory(recordDir) != 0) {
        std::printf("Cannot create folder '%s'\n", recordDir);
        CloseWindow();
        return 1;
    }

    int frame = 0;
    while (!WindowShouldClose()) {
        float dt = std::min(GetFrameTime(), 0.1f);

        if (IsKeyPressed(KEY_S)) app.style = app.style == Style::A ? Style::B : Style::A;
        if (IsKeyPressed(KEY_L)) app.lang = (app.lang + 1) % kLangCount;
        if (IsKeyPressed(KEY_H)) app.hybrid = !app.hybrid;
        if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD))
            app.distance = std::min(3.0f, app.distance + 0.25f);
        if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT))
            app.distance = std::max(0.5f, app.distance - 0.25f);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Vector2 m = GetMousePosition();
            Rectangle s = ScreenRect(ownerPhone);
            if (CheckCollisionPointRec(m, s)) Tap(app, {m.x - s.x, m.y - s.y});
        }

        if (recordDir) {
            Update(app, kRecordStep);
            GhostFinger(app, nextTap);
        } else {
            Update(app, screenshotPath ? 1.0f / 60.0f : dt);
        }
        if (app.hybrid) RenderFarView(app, far);

        BeginDrawing();
        ClearBackground(kBackground);

        float ox = ownerPhone.x + kPhoneW / 2, sx = observerPhone.x + kPhoneW / 2;
        const Texts& t = Tr(app);
        DrawTextCentered(app.uiFont, t.ownerTitle, {ox, 30}, 20, RAYWHITE);
        DrawTextCentered(app.uiFont, t.ownerSub, {ox, 55}, 15, kTextDim);
        DrawTextCentered(app.uiFont, t.sideTitle, {sx, 30}, 20, RAYWHITE);
        std::string sideSub = t.sideSub;
        if (app.hybrid) {
            char buf[96];
            std::snprintf(buf, sizeof buf, t.sideSubHybrid, app.distance);
            sideSub = buf;
            if (app.lang != 0) std::replace(sideSub.begin(), sideSub.end(), '.', ',');  // 1,0 м
        }
        DrawTextCentered(app.uiFont, sideSub.c_str(), {sx, 55}, 15, kTextDim);

        DrawPhone(app, ownerPhone, true, far);
        DrawPhone(app, observerPhone, false, far);

        float cx = kWindowW / 2.0f;
        DrawTextFit(app.uiFont, t.help, {cx, 862}, 15, kWindowW - 24.0f, kTextDim);
        std::string pinHint = app.customPin
                                  ? std::string(t.customPin)
                                  : std::string(t.demoCode) + kDefaultPin + "  ·  " + t.ownCode;
        DrawTextCentered(app.uiFont, pinHint.c_str(), {cx, 884}, 15, kTextDim);

        // Режим снимка: даём цифрам всплыть 120 кадров, сохраняем кадр и выходим.
        // Снимаем до показа, пока кадр целиком в буфере. TakeScreenshot из raylib
        // не подходит: он отбрасывает папку из пути.
        bool lastShot = screenshotPath && frame + 1 == 120;
        if (recordDir || lastShot) {
            rlDrawRenderBatchActive();
            Image shot = LoadImageFromScreen();
            ExportImage(shot, recordDir ? TextFormat("%s/frame%04d.png", recordDir, frame) : screenshotPath);
            UnloadImage(shot);
        }

        EndDrawing();
        ++frame;
        if (lastShot) break;
        if (recordDir) {
            if (app.mode == Mode::Unlocked && unlockedAt < 0.0f) unlockedAt = app.time;
            bool done = unlockedAt >= 0.0f && app.time - unlockedAt > 1.4f;
            if (done || frame >= 600) {  // 600 кадров = 30 с: код так и не набрался
                std::printf("Recorded %d frames to %s\n", frame, recordDir);
                break;
            }
        }
    }

    if (app.uiFont.texture.id != GetFontDefault().texture.id) UnloadFont(app.uiFont);
    if (app.digitFont.texture.id != GetFontDefault().texture.id) UnloadFont(app.digitFont);
    if (app.glyphFont.texture.id != GetFontDefault().texture.id) UnloadFont(app.glyphFont);
    for (auto& [key, tex] : gTiles) UnloadTexture(tex);
    for (auto& rt : far.levels) UnloadRenderTexture(rt);
    CloseWindow();
    return 0;
}
