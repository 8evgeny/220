#include "settingsmanager.h"
#include "gpf/auto_tuner.h"
#include "gpf/platform_identifier.h"
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMetaType>
#include <QList>
#include <QPair>
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <vector>

namespace {

// Запрещённые зоны оси: "lo1:hi1;lo2:hi2" (градусы PID). Разбор защитный:
// кривые токены отбрасываются, пары lo>hi переставляются, границы сужаются
// до пределов оси. Возвращается нормализованная строка для обратной записи.
static QString parseForbiddenZones(const QString &raw, float minDeg, float maxDeg,
                                   QList<QPair<float, float>> &out)
{
    out.clear();
    QStringList normalized;
    const QStringList tokens = raw.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &token : tokens) {
        const QString t = token.trimmed();
        const QStringList parts = t.split(QLatin1Char(':'), Qt::KeepEmptyParts);
        bool okLo = false, okHi = false;
        float lo = 0.0f, hi = 0.0f;
        if (parts.size() == 2) {
            lo = parts.at(0).trimmed().toFloat(&okLo);
            hi = parts.at(1).trimmed().toFloat(&okHi);
        }
        if (!okLo || !okHi || !std::isfinite(lo) || !std::isfinite(hi)) {
            qWarning() << "[CFG] Forbidden_Zones: skip malformed token" << t;
            continue;
        }
        if (lo > hi) std::swap(lo, hi);
        const float zlo = qBound(minDeg, lo, maxDeg);
        const float zhi = qBound(minDeg, hi, maxDeg);
        if (!(zlo < zhi)) {
            qWarning() << "[CFG] Forbidden_Zones: skip degenerate/out-of-limits token" << t;
            continue;
        }
        if (out.size() >= AxisTransform::kMaxForbidden) {
            qWarning() << "[CFG] Forbidden_Zones: more than" << AxisTransform::kMaxForbidden
                       << "zones per axis — ignore rest:" << t;
            continue;
        }
        out.append(qMakePair(zlo, zhi));
        normalized.append(QStringLiteral("%1:%2").arg(QString::number(zlo, 'g', 6),
                                                       QString::number(zhi, 'g', 6)));
    }
    return normalized.join(QLatin1Char(';'));
}

// Предел S-профиля (SetPos.*) из config.ini: пропускаем ТОЛЬКО конечные
// положительные значения. NaN/Inf/0/отрицательные/мусор → дефолт
// MotionProfileConfig, с предупреждением в [CFG]. Пороги не ослабляем.
static float positiveLimit(const QSettings &settings, const QString &key, float fallback)
{
    bool ok = false;
    const double v = settings.value(key, static_cast<double>(fallback)).toDouble(&ok);
    if (!ok || !std::isfinite(v) || v <= 0.0) {
        qWarning() << "[CFG]" << key
                   << "invalid (must be finite positive) → fallback" << fallback;
        return fallback;
    }
    return static_cast<float>(v);
}

// Пара AUTOTUNE → SETPOS: пропускаем ТОЛЬКО конечные правдоподобные усиления.
// Kp строго положительный, Kd неотрицательный (0 — допустимый выбор для оси,
// которая не нуждается в демпфировании). NaN/Inf/мусор/отрицания отбрасываются
// и как результат автонастройки, и как уже сохранённое значение в config.ini.
// ЯВНАЯ защита от «валидного результата с нулевой парой» (дыра Г5): если все
// кандидаты отклонены (REJECT на финале), автотюнер оставляет
// m_bestKp/m_bestKd = 0, но result.valid может быть true (passed>0). Kp=0 —
// не усиление, а отсутствие контура: такую пару нельзя ни записать, ни
// восстановить — иначе SETPOS уйдёт на конфигные 5/0.5 и 5/0 и раскачает
// вертикаль. Один и тот же предикат применяется к результату, к уже
// сохранённой паре и к полной перезаписи конфига.
static bool validAutotuneGains(float kpYaw, float kdYaw,
                               float kpPitch, float kdPitch)
{
    // Отдельная явная проверка: ни одна ось не может работать с Kp<=0,
    // в том числе когда «валидный» результат пришёл с нулевой парой.
    if (!(kpYaw > 0.0f) || !(kpPitch > 0.0f))
        return false;

    const bool yawAxis = std::isfinite(kpYaw) && kpYaw > 0.0f &&
                         std::isfinite(kdYaw) && kdYaw >= 0.0f;
    const bool pitchAxis = std::isfinite(kpPitch) && kpPitch > 0.0f &&
                           std::isfinite(kdPitch) && kdPitch >= 0.0f;
    return yawAxis && pitchAxis;
}

// Результат автотюнера пригоден для записи только вместе с рабочей парой:
// флаг valid сам по себе недостаточен (REJECT-финал даёт valid=true и Kp=0).
static bool validAutotuneResult(const AutotuneResult &result)
{
    return result.valid &&
           validAutotuneGains(result.kpYaw, result.kdYaw,
                              result.kpPitch, result.kdPitch);
}

// Та же проверка для пары, уже лежащей в памяти/на диске.
static bool savedAutotuneGainsUsable(const SettingsManager::AutotuneGainsCfg &ag)
{
    return ag.valid &&
           validAutotuneGains(ag.kpYaw, ag.kdYaw, ag.kpPitch, ag.kdPitch);
}

// Синхронизация per-field provenance с плоскими ключами PlatformModel.*.
// measured=false ⇒ fitted=true ВСЕГДА;.valid=false НЕ превращается в измерение.
static void syncPlatformModelFields(PlatformModelCfg &pm)
{
    auto fill = [&pm](ModelFieldCfg &f, double value, bool measured, int n,
                      const char *why, const char *src) {
        f.value = value;
        f.valid = pm.valid && measured;
        f.measured = pm.valid && measured;
        f.fitted = !(pm.valid && measured);
        f.n = pm.valid ? n : 0;
        if (pm.valid) { f.reason = why; f.source = src; }
        else { f.reason = "no certified model (PlatformModel.Valid=false)";
               f.source = "fitted default (not a board measurement)"; }
    };
    fill(pm.dt, pm.dtMs, pm.dtMeasured, 0, "median control-sample period", "config.ini");
    fill(pm.quant, pm.quantDeg, pm.quantMeasured, 0, "angle quantization", "config.ini");
    fill(pm.delay, pm.delayMs, pm.delayMeasured, pm.delayN,
         "median of isolated |cmd|>=8 edges", "config.ini");
    fill(pm.tau, pm.tauMs, pm.tauMeasured, pm.tauN,
         "log-slope fit with R^2>=0.60", "config.ini");
    fill(pm.res, pm.resHz, pm.resMeasured, pm.resN,
         "zero-crossing period", "config.ini");
    fill(pm.zetaF, pm.zeta, pm.zetaMeasured, pm.resN,
         "log decrement", "config.ini");
    fill(pm.biasYawF, pm.biasYaw, pm.biasYawMeasured, pm.biasN,
         "stationary Hold windows", "config.ini");
    fill(pm.biasPitchF, pm.biasPitch, pm.biasPitchMeasured, pm.biasN,
         "stationary Hold windows", "config.ini");
    fill(pm.cross, pm.crossCoupling, pm.crossMeasured, 0,
         "single-axis step ratio", "config.ini");
    fill(pm.dirF, pm.dir, pm.dirMeasured, pm.dirN,
         "response sign in >=6 edges", "config.ini");
    fill(pm.vmax, pm.vmaxDegS, pm.vmaxMeasured, pm.vmaxN,
         "safe speed plateau inside corridor", "config.ini");
    fill(pm.accel, pm.accelDegS2, false, 0,
         "theoretical limit", "fitted default (not a board measurement)");
    fill(pm.slew, pm.slewDegS, false, 0,
         "host drive limit", "fitted default (not a board measurement)");
}

static QString variantToIni(const QVariant &v)
{
    if (v.userType() == QMetaType::Bool)
        return v.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (v.userType() == QMetaType::Float || v.userType() == QMetaType::Double)
        return QString::number(v.toDouble(), 'g', 9);

    QString s = v.toString();
    // QSettings обрезает некавыченные значения по '#'/';' и по краевым пробелам.
    // Такие строки пишем кавычками, иначе записанное значение не прочитается
    // обратно (например, URL с ';' в параметрах).
    if (s.contains(QLatin1Char('#')) || s.contains(QLatin1Char(';')) ||
        s.startsWith(QLatin1Char(' ')) || s.endsWith(QLatin1Char(' ')) ||
        s.startsWith(QLatin1Char('\t')) || s.endsWith(QLatin1Char('\t'))) {
        s.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
        s.replace(QLatin1Char('"'), QLatin1String("\\\""));
        return QLatin1Char('"') + s + QLatin1Char('"');
    }
    return s;
}

// ─────────────────────────────────────────────────────────────────────
// ЕДИНЫЙ писатель config.ini
//
// Раньше сосуществовали два writer'а: QSettings::setValue() (переписывал файл
// целиком, переставляя ключи и съедая комментарии) и прямой writer (дописывал
// ключ в конец файла при отсутствии). Теперь запись только одна: читаем файл
// байт в байт, точечно правим VALUE, при необходимости переносим ключ из
// «секционного» представления в плоский [General], затем пишем temp-файл
// рядом, fsync и atomic rename. Исходник при любой ошибке не трогается.
// ─────────────────────────────────────────────────────────────────────

struct IniLine {
    QByteArray text;        // строка целиком, включая '\n'/'\r\n'
    QString    section;     // секция строки; пустая = неявный [General]
    int        eqPos = -1;  // позиция '=' в теле строки
    bool       isSection = false;
    bool       isAssignment = false;
    bool       isComment = false;
};

static QByteArray lineBody(const QByteArray &text)
{
    QByteArray b = text;
    if (b.endsWith('\n')) b.chop(1);
    if (b.endsWith('\r')) b.chop(1);
    return b;
}

static QByteArray lineEol(const QByteArray &text)
{
    if (text.endsWith("\r\n")) return QByteArray("\r\n");
    if (text.endsWith('\n')) return QByteArray("\n");
    return QByteArray();
}

static bool isBlankOrComment(const QByteArray &body)
{
    const QByteArray t = body.trimmed();
    return t.isEmpty() || t.startsWith('#') || t.startsWith(';');
}

static QList<IniLine> parseIni(const QByteArray &data)
{
    QList<IniLine> out;
    QString section;
    int pos = 0;
    while (pos < data.size()) {
        const int nl = data.indexOf('\n', pos);
        const int end = (nl < 0) ? data.size() : nl + 1;
        IniLine l;
        l.text = data.mid(pos, end - pos);
        const QByteArray body = lineBody(l.text);
        const QByteArray t = body.trimmed();
        // Признак комментария нужен миграции секций: строка-комментарий не
        // должна исчезать вместе с «опустевшей» секцией.
        l.isComment = t.startsWith('#') || t.startsWith(';');

        if (!t.isEmpty() && t.startsWith('[')) {
            const int rb = t.indexOf(']');
            if (rb > 1) {
                l.isSection = true;
                section = QString::fromUtf8(t.mid(1, rb - 1)).trimmed();
            }
        }
        l.section = section;

        if (!l.isSection && !isBlankOrComment(body)) {
            const int eq = body.indexOf('=');
            if (eq > 0) {
                l.isAssignment = true;
                l.eqPos = eq;
            }
        }
        out.append(l);
        pos = end;
    }
    return out;
}

static bool isGeneralSection(const QString &s)
{
    return s.isEmpty() || s.compare(QStringLiteral("General"), Qt::CaseInsensitive) == 0;
}

// QSettings при записи группированных ключей может использовать '\' как
// разделитель вложенных групп (например, [MPEG-TS] SRT\FEC\Enabled=...).
// Приводим любое такое представление к плоскому имени ключа.
static QString qualifiedKey(const IniLine &l, const QByteArray &body)
{
    QString k = QString::fromUtf8(body.left(l.eqPos)).trimmed();
    k.replace(QLatin1Char('\\'), QLatin1Char('.'));
    return isGeneralSection(l.section) ? k : l.section + QLatin1Char('.') + k;
}

// Возвращает true, если строка задаёт нужный ключ. flatGeneral = true только
// для «правильной» формы: плоский ключ в [General]. Всё остальное (ключ в
// другой секции, ключ с '\', дубли) подлежит удалению при миграции.
static bool matchesKey(const IniLine &l, const QString &target, bool *flatGeneral)
{
    if (!l.isAssignment) return false;
    const QByteArray body = lineBody(l.text);
    if (qualifiedKey(l, body) != target) return false;
    const QByteArray raw = body.left(l.eqPos);
    if (flatGeneral)
        *flatGeneral = isGeneralSection(l.section) &&
                       QString::fromUtf8(raw).trimmed() == target &&
                       !raw.contains('\\');
    return true;
}

// QSettings считает началом комментария ПЕРВЫЙ непокавыченный '#' или ';',
// даже если перед ним нет пробела (проверено: "Url=http://a;b" читается как
// "http://a"). Раньше writer требовал пробел и потому съедал такой «хвост» при
// обновлении значения. Кавычки и escape внутри них защищают символы значения.
static int inlineCommentPos(const QByteArray &valArea)
{
    bool quoted = false;
    bool escaped = false;
    for (int i = 0; i < valArea.size(); ++i) {
        const char c = valArea.at(i);
        if (escaped) { escaped = false; continue; }
        if (quoted && c == '\\') { escaped = true; continue; }
        if (c == '"') { quoted = !quoted; continue; }
        if (!quoted && (c == '#' || c == ';')) return i;
    }
    return -1;
}

// Меняем только значение: ключ, отступы до/после '=', inline-комментарий
// ('#' или ';') и перевод строки остаются байт в байт.
static QByteArray replaceValue(const IniLine &l, const QByteArray &value)
{
    const QByteArray body = lineBody(l.text);
    const QByteArray afterEq = body.mid(l.eqPos + 1);
    int lead = 0;
    while (lead < afterEq.size() && (afterEq.at(lead) == ' ' || afterEq.at(lead) == '\t'))
        ++lead;

    const QByteArray valArea = afterEq.mid(lead);
    const int comment = inlineCommentPos(valArea);
    const QByteArray oldVal  = (comment < 0) ? valArea : valArea.left(comment);
    const QByteArray commentPart = (comment < 0) ? QByteArray() : valArea.mid(comment);

    int vs = oldVal.size();
    while (vs > 0 && (oldVal.at(vs - 1) == ' ' || oldVal.at(vs - 1) == '\t'))
        --vs;

    return body.left(l.eqPos + 1) + afterEq.left(lead) + value +
           oldVal.mid(vs) + commentPart + lineEol(l.text);
}

// Атомарная замена: temp рядом с файлом → write → flush → fsync → rename.
// При любой ошибке temp удаляется, исходный файл остаётся нетронутым.
static bool atomicWrite(const QString &path, const QByteArray &data, QString *err)
{
    const QFileInfo fi(path);
    const QString dir = fi.absolutePath();
    const QString tmpName = dir + QStringLiteral("/.") + fi.fileName() +
                            QStringLiteral(".tmp.") + QString::number(::getpid());
    QString tmp = tmpName;

    auto fail = [&](const QString &msg) {
        QFile::remove(tmp);
        if (err) *err = msg;
        return false;
    };

    // NewOnly = O_EXCL: не перезаписываем оставшийся от прошлого запуска temp
    // и не идём за симлинком с таким именем. Если файл уже есть — берём другое
    // имя, а не трогаем чужой fd.
    QFile out;
    bool opened = false;
    for (int attempt = 0; attempt < 32; ++attempt) {
        tmp = tmpName + (attempt ? QStringLiteral(".") + QString::number(attempt)
                                 : QString());
        out.setFileName(tmp);
        if (out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::NewOnly)) {
            opened = true;
            break;
        }
        // FileExistsError есть только в Qt6; QFile::exists() работает в обеих
        // версиях и означает «имя занято — пробуем другое».
        if (!QFile::exists(tmp))
            return fail(out.errorString());
    }
    if (!opened)
        return fail(QStringLiteral("cannot create unique temp config"));

    const qint64 written = out.write(data);
    if (written != data.size() || written < 0) {
        out.close();
        return fail(QStringLiteral("short write to temp config"));
    }
    if (!out.flush()) {
        out.close();
        return fail(QStringLiteral("flush failed: ") + out.errorString());
    }
    const int fd = out.handle();
    if (fd >= 0 && fi.exists()) {
        // rename подменяет inode: без fchown новый файл остался бы в собственности
        // демона (обычно root) даже если исходный конфиг принадлежал пользователю.
        // best effort: при недостатке прав просто оставляем владельца процесса.
        ::fchown(fd, fi.ownerId(), fi.groupId());
    }
    if (fd < 0 || ::fsync(fd) != 0) {
        const QString msg = (fd < 0) ? QStringLiteral("no fd for fsync")
                                     : QString::fromLatin1(std::strerror(errno));
        out.close();
        return fail(QStringLiteral("fsync failed: ") + msg);
    }
    out.close();

    if (fi.exists())
        QFile::setPermissions(tmp, fi.permissions());

    if (::rename(QFile::encodeName(tmp).constData(),
                 QFile::encodeName(path).constData()) != 0)
        return fail(QString::fromLatin1(std::strerror(errno)));

    // rename atomically substitutes the inode; fsync the directory as well so
    // the substitution itself survives a power loss (best effort).
    const int dfd = ::open(QFile::encodeName(dir).constData(), O_RDONLY | O_DIRECTORY);
    if (dfd >= 0) {
        ::fsync(dfd);
        ::close(dfd);
    }
    return true;
}

static bool applyIniUpdates(const QString &path,
                            const QList<QPair<QString, QByteArray>> &updates,
                            bool *changed, QString *err)
{
    if (changed) *changed = false;
    if (updates.isEmpty()) return true;

    // Оставляем только последнее значение каждого ключа внутри пакета.
    QList<QPair<QString, QByteArray>> ups;
    for (const auto &u : updates) {
        bool replaced = false;
        for (auto &x : ups) {
            if (x.first == u.first) { x.second = u.second; replaced = true; break; }
        }
        if (!replaced) ups.append(u);
    }

    QByteArray data;
    QFile in(path);
    if (in.exists()) {
        if (!in.open(QIODevice::ReadOnly)) {
            if (err) *err = in.errorString();
            return false;
        }
        data = in.readAll();   // бинарный режим: CRLF и комментарии не трогаем
        in.close();
    } else {
        data = "[General]\n";
    }

    // BOM убираем только на время разбора: иначе первый "[General]" не
    // распознаётся как секция и writer добавляет второй заголовок.
    const QByteArray bom = data.startsWith(QByteArray("\xEF\xBB\xBF", 3))
            ? QByteArray("\xEF\xBB\xBF", 3) : QByteArray();
    const QByteArray iniData = data.mid(bom.size());
    const QByteArray eol = iniData.contains("\r\n") ? QByteArray("\r\n") : QByteArray("\n");
    QList<IniLine> lines = parseIni(iniData);
    std::vector<bool>       drop(lines.size(), false);
    std::vector<QByteArray> repl(lines.size());
    QList<QByteArray>       newLines;

    for (const auto &u : ups) {
        int keep = -1;
        for (int i = 0; i < lines.size(); ++i) {
            bool flat = false;
            if (!matchesKey(lines[i], u.first, &flat)) continue;
            if (flat && keep < 0)
                keep = i;                 // эта строка обновляется на месте
            else
                drop[i] = true;           // дубль или «секционная» форма → удалить
        }
        if (keep >= 0)
            repl[keep] = replaceValue(lines[keep], u.second);
        else
            newLines.append(u.first.toUtf8() + '=' + u.second + eol);
    }

    // Миграция из «секционного» представления могла опустошить секцию.
    // Убираем её заголовок только если в ней не осталось ни ключей, ни
    // комментариев — настоящие секции с содержимым не трогаем.
    QSet<QString> emptiedSections;
    for (int i = 0; i < lines.size(); ++i)
        if (drop[i] && !isGeneralSection(lines[i].section))
            emptiedSections.insert(lines[i].section);
    for (const QString &sec : emptiedSections) {
        bool hasContent = false;
        for (int i = 0; i < lines.size(); ++i) {
            if (drop[i] || lines[i].section != sec) continue;
            if (lines[i].isAssignment || lines[i].isComment) { hasContent = true; break; }
        }
        if (hasContent) continue;
        for (int i = 0; i < lines.size(); ++i)
            if (lines[i].section == sec) drop[i] = true;
    }

    bool hasGeneralHeader = false;
    int insertAt = lines.size();   // по умолчанию — конец неявного [General]
    for (int i = 0; i < lines.size(); ++i) {
        if (!lines[i].isSection) continue;
        if (isGeneralSection(lines[i].section))
            hasGeneralHeader = true;
        else { insertAt = i; break; }     // перед первой «чужой» секцией
    }

    QByteArray out;
    // Дописываемые ключи отделяем переводом строки: последняя строка файла
    // может не заканчиваться '\n', иначе получится "Key=1New.Key=2".
    auto appendNewLines = [&]() {
        for (const QByteArray &nl : newLines) {
            if (!out.isEmpty() && !out.endsWith('\n') && !out.endsWith('\r'))
                out += eol;
            out += nl;
        }
    };

    if (!hasGeneralHeader && !newLines.isEmpty())
        out += QByteArray("[General]") + eol;

    for (int i = 0; i < lines.size(); ++i) {
        if (i == insertAt) appendNewLines();
        if (drop[i]) continue;
        out += repl[i].isNull() ? lines[i].text : repl[i];
    }
    if (insertAt >= lines.size()) appendNewLines();

    if (out == iniData) return true;   // writeAllSettings() повторно — диск не трогаем

    if (!atomicWrite(path, bom + out, err)) return false;
    if (changed) *changed = true;
    return true;
}

} // namespace

SettingsManager::SettingsManager(QString settings_file_name , QObject *parent)
    : QObject(parent)
    , settings_file_name {settings_file_name}
{
    // Путь копируется в поток: при таймауте дренажа поток отсоединяется и не
    // должен обращаться к уже разрушаемому SettingsManager.
    m_saveThread = std::thread(&SettingsManager::saveThreadFunc, this,
                               settings_file_name, m_saveState);
}

SettingsManager::~SettingsManager()
{
    // Дренируем очередь при выходе: в отличие от старого detach(), инициатор
    // дожидается завершения потока (но не вечно — fsync на накопителе может
    // заблокироваться, тогда поток отсоединяется, чтобы не вешать shutdown).
    // mutex/condvar/очередь живут в m_saveState, поэтому detached-поток не
    // обращается к полям уже разрушенного объекта.
    const auto st = m_saveState;
    {
        std::lock_guard<std::mutex> lk(st->mutex);
        st->stop = true;
    }
    st->cv.notify_all();
    if (m_saveThread.joinable()) {
        std::unique_lock<std::mutex> lk(st->mutex);
        const bool finished = st->cv.wait_for(lk, std::chrono::seconds(3),
                                              [&st]{ return st->done; });
        lk.unlock();
        if (finished) m_saveThread.join();
        else m_saveThread.detach();
    }
}

void SettingsManager::enqueueSave(const QString &key, const QVariant &value)
{
    enqueueSave(QList<QPair<QString, QVariant>>{{key, value}});
}

void SettingsManager::enqueueSave(const QList<QPair<QString, QVariant>> &items,
                                  bool replaceAll)
{
    if (items.isEmpty()) return;
    const auto st = m_saveState;
    {
        std::lock_guard<std::mutex> lk(st->mutex);
        if (st->stop) return;
        if (replaceAll) {
            // Полный снимок всех настроек перекрывает любые отложенные правки.
            st->queue.clear();
        }
        // НЕ трогаем уже стоящие в очереди пакеты: попытка «удалить дубли»
        // раскалывала полный снимок на десятки теоретически лишних записей.
        // Все пакеты, накопленные к моменту пробуждения потока, сливаются
        // в один проход с правилом «последнее значение ключа побеждает».
        st->queue.push_back(SaveReq{items});
    }
    st->cv.notify_one();
}

void SettingsManager::saveThreadFunc(const QString &cfgPath,
                                     std::shared_ptr<SaveState> st)
{
    qDebug() << "[CFG-SAVE] single writer thread started, file =" << cfgPath;

    for (;;) {
        QList<QPair<QString, QVariant>> merged;
        {
            std::unique_lock<std::mutex> lk(st->mutex);
            st->cv.wait(lk, [&st]{ return st->stop || !st->queue.empty(); });
            if (st->stop && st->queue.empty()) {
                st->done = true;
                lk.unlock();
                st->cv.notify_all();
                break;
            }
            // Сливаем всё накопленное в ОДИН проход по файлу.
            while (!st->queue.empty()) {
                SaveReq req = std::move(st->queue.front());
                st->queue.pop_front();
                for (const auto &kv : req.items) {
                    bool replaced = false;
                    for (auto &m : merged) {
                        if (m.first == kv.first) { m.second = kv.second; replaced = true; break; }
                    }
                    if (!replaced) merged.append(kv);
                }
            }
        }

        QList<QPair<QString, QByteArray>> batch;
        batch.reserve(merged.size());
        for (const auto &kv : merged)
            batch.append(qMakePair(kv.first, variantToIni(kv.second).toUtf8()));

        QString err;
        bool changed = false;
        const bool ok = applyIniUpdates(cfgPath, batch, &changed, &err);
        if (!ok) {
            // Исходный файл не тронут — можно безопасно повторить позже.
            qWarning() << "[CFG-SAVE] FAILED (original file intact)" << err
                       << "keys:" << batch.size();
        } else {
            qDebug() << "[CFG-SAVE] applied keys:" << batch.size()
                     << "changed:" << changed << "→" << cfgPath;
        }
    }
}

void SettingsManager::loadSettings()
{
    QSettings settings(settings_file_name, QSettings::IniFormat);
    qDebug() << settings.fileName();

    // ================================================================
    // Network
    // ================================================================
    settings_store.ip_dev           = settings.value("Network.IP_Edge2", "192.168.1.96").toString();
    settings_store.ip_host          = settings.value("Network.IP_HostPC", "192.168.1.54").toString();
    settings_store.udp_port_host    = settings.value("Network.UDP_Port_Edge2", 52515).toInt();
    settings_store.udp_port_dev     = settings.value("Network.UDP_Port_HostPC", 52516).toInt();
    settings_store.ctrlAutoCalibPort = settings.value("Network.CtrlAutoCalibPort", 52517).toInt();
    // Период телеметрии: 40 мс = 25 Гц (как раньше). 10..1000 мс.
    settings_store.telemetry_period_ms =
            qBound(10, settings.value("Network.Telemetry_Period_MS", 40).toInt(), 1000);

    // IP назначения UDP-телеметрии. Если ключ отсутствует (старый конфиг)
    // или пуст — наследуем общий IP_HostPC (обратная совместимость).
    settings_store.ip_telemetry = settings.value("Network.IP_Telemetry", settings_store.ip_host).toString();
    if (settings_store.ip_telemetry.trimmed().isEmpty())
        settings_store.ip_telemetry = settings_store.ip_host;

    // ================================================================
    // MPEG-TS (общие)
    // ================================================================
    settings_store.mpeg_ts_en            = settings.value("MPEG-TS.Enable", true).toBool();
    settings_store.mpeg_ts_telemetry_en  = settings.value("MPEG-TS.Telemetry_Enable", true).toBool();
    // Режим автономной UDP-телеметрии: false (выкл) / true (unicast) / multicast.
    // Значение нормализуется: any невалидное → false.
    {
        const QString raw = settings.value("Network.UDP_Telemetry_Enable", "false")
                                .toString().trimmed().toLower();
        if (raw == "true" || raw == "1" || raw == "unicast")
            settings_store.udp_telemetry_mode = "true";
        else if (raw == "multicast" || raw == "mc")
            settings_store.udp_telemetry_mode = "multicast";
        else
            settings_store.udp_telemetry_mode = "false";
    }
    settings_store.mpeg_ts_port          = settings.value("MPEG-TS.UDP_Port", 52516).toInt();
    // Периодическая диагностика [Bridge]/[Diag]: по умолчанию ВЫКЛЮЧЕНА (тихо в
    // проде); true — включить периодический дамп моста encode→transport для отладки.
    settings_store.mpeg_ts_diag_logs     = settings.value("MPEG-TS.Diag_Logs", false).toBool();

    // Плагин видео-энкодера MPEG-TS. По умолчанию аппаратный Rockchip MPP.
    // x265enc / openh264enc — программные fallback'ы, нужные для QEMU-моделирования,
    // где нет /dev/mpp_service и самого mpph265enc. Whitelist с возвратом
    // на mpph265enc: опечатка в конфиге не должна ломать продовый пайплайн.
    {
        const QString raw = settings.value("MPEG-TS.Encoder_Plugin", "mpph265enc")
                                .toString().trimmed().toLower();
        if (raw == "mpph265enc" || raw == "x265enc" || raw == "openh264enc") {
            settings_store.mpeg_ts_encoder_plugin = raw;
        } else {
            qWarning() << "[CFG] MPEG-TS.Encoder_Plugin=" << raw
                       << "unsupported → fallback mpph265enc";
            settings_store.mpeg_ts_encoder_plugin = "mpph265enc";
        }
    }

    // Формат углов в исходящей телеметрии (ANGLE_Y / ANGLE_Z):
    //   unsigned (по умолчанию) — [0; 360), старое поведение;
    //   signed                 — [-180; 180], знаковые углы без перевода.
    {
        const QString raw = settings.value("Telemetry.Angle_Mode", "unsigned")
                                .toString().trimmed().toLower();
        if (raw == "signed" || raw == "-180_180" || raw == "180")
            settings_store.telemetry_angle_mode = "signed";
        else
            settings_store.telemetry_angle_mode = "unsigned";
    }

    // ================================================================
    // MPEG-TS SRT (включая FEC — только для SRT)
    // ================================================================
    settings_store.mpeg_ts_use_srt           = settings.value("MPEG-TS.SRT.Use_SRT", false).toBool();
    // Latency выровнена с клиентом ISTOK CorsairTerminal (FFmpeg SRT listener latency=200000).
    // Расхождение latency caller/listener вызывает constant tlpktdrop и «зависание» потока.
    settings_store.mpeg_ts_srt_latency_ms    = settings.value("MPEG-TS.SRT.Latency_MS", 200).toInt();
    settings_store.mpeg_ts_srt_tlpktdrop     = settings.value("MPEG-TS.SRT.TLPKTDROP", true).toBool();

    // Кол-во TS-пакетов (188 байт) в одной SRT payload-посылке.
    // Диапазон: 1..7. Итоговый payload = count * 188.
    // 7 * 188 = 1316 — совпадает с payload_size по умолчанию у клиента (FFmpeg/libsrt),
    // а также с PUMP_CHUNK в GST_Wrapper: границы SRT-payload и TS-пакетов совпадают.
    const int tsPktCount = settings.value("MPEG-TS.SRT.TS_Packet_Count", 7).toInt();
    settings_store.mpeg_ts_srt_ts_packet_count  = qBound(1, tsPktCount, 7);

    // FEC (вложен в SRT). По умолчанию ВЫКЛЮЧЕН: клиент (FFmpeg 6.1 / libavformat)
    // не умеет пробрасывать SRTO_PACKETFILTER и не может принять FEC от сервера —
    // односторонний FEC давал лишние задержки и потери потока.
    settings_store.mpeg_ts_srt_fec_enabled = settings.value("MPEG-TS.SRT.FEC.Enabled", false).toBool();
    settings_store.mpeg_ts_srt_fec_cols    = qBound(2,   settings.value("MPEG-TS.SRT.FEC.Cols", 5).toInt(), 255);
    settings_store.mpeg_ts_srt_fec_rows    = qBound(1,   settings.value("MPEG-TS.SRT.FEC.Rows", 36).toInt(), 255);

    QString fecLayout = settings.value("MPEG-TS.SRT.FEC.Layout", "staircase").toString().trimmed().toLower();
    if (fecLayout != "staircase" && fecLayout != "even") {
        fecLayout = "staircase";
    }
    settings_store.mpeg_ts_srt_fec_layout = fecLayout;

    QString fecArq = settings.value("MPEG-TS.SRT.FEC.ARQ", "always").toString().trimmed().toLower();
    if (fecArq != "always" && fecArq != "onreq" && fecArq != "never") {
        fecArq = "always";
    }
    settings_store.mpeg_ts_srt_fec_arq = fecArq;

    // ================================================================
    // TrackerControl (vdb_vrt_tracker_adapter)
    // ================================================================
    settings_store.trackerCtl.useAdapter = settings.value("TrackerControl.Use_Adapter", false).toBool();
    settings_store.trackerCtl.stepMs     = qBound(5, settings.value("TrackerControl.Step_MS", 20).toInt(), 200);
    // Период такта AUTOTUNE: по умолчанию 20 мс (старое поведение), допуск 5..100.
    // Отделен от Step_MS: смена периода автотюнера не должна менять PID-контур.
    settings_store.trackerCtl.autotunePeriodMs =
            qBound(5, settings.value("TrackerControl.Autotune_Period_MS", 20).toInt(), 100);
    // Частота кадров в ветке трекера. Камера отдаёт ФИКСИРОВАННУЮ частоту (v4l2 её
    // не изменяет), поэтому videorate может только понизить поток:
    //   0  — без videorate, все нативные кадры камеры (TV/ИК до 60 Гц по даташитам);
    //   >0 — отдельный videorate с заданной частотой, НЕЗАВИСИМО от кодировщика
    //        (*_Target_FPS). Значения выше частоты камеры бессмысленны (дубли кадров).
    settings_store.trackerCtl.trackerFps = qBound(0, settings.value("TrackerControl.Tracker_FPS", 0).toInt(), 120);

    // ─── Экспериментальные режимы скорости/точности реакции ───
    // ВСЕ по умолчанию false: старый конфиг без этих ключей получает прежнее
    // поведение демона (опрос 10 мс, PID без dt, без FF и без 2-DOF).
    settings_store.trackerCtl.useDtPid        = settings.value("TrackerControl.Use_Dt_PID",        false).toBool();
    settings_store.trackerCtl.useVelocityFF   = settings.value("TrackerControl.Use_Velocity_FF",   false).toBool();
    settings_store.trackerCtl.useTwoDof       = settings.value("TrackerControl.Use_TwoDOF",       false).toBool();
    settings_store.trackerCtl.eventDrivenStep = settings.value("TrackerControl.Event_Driven_Step", false).toBool();
    // Период быстрого опроса координат, мс (2..100). 10 — текущий период, 2 — быстрый режим.
    settings_store.trackerCtl.pollFastMs =
            qBound(2, settings.value("TrackerControl.Poll_Fast_MS", 10).toInt(), 100);
    // Отладочный дамп таймингов контура: период автонастройки включаем сюда же,
    // чтобы по логу сразу было видно, с каким периодом стартует AUTOTUNE.
    qDebug() << "[CFG] TrackerControl timings: Step_MS=" << settings_store.trackerCtl.stepMs
             << "Autotune_Period_MS=" << settings_store.trackerCtl.autotunePeriodMs
             << "Poll_Fast_MS=" << settings_store.trackerCtl.pollFastMs;

    // Slew_Limit: макс. прирост скорости ГСП за шаг контура (°/с).
    // 10 — старое захардкоженное значение; диапазон 1..200.
    settings_store.trackerCtl.slewLimit =
            static_cast<float>(qBound(1.0, settings.value("TrackerControl.Slew_Limit", 10.0).toDouble(), 200.0));
    settings_store.trackerCtl.useTrackLeadBrake =
        settings.value("TrackerControl.Use_Track_Lead_Brake", false).toBool();
    settings_store.trackerCtl.useGainSched =
        settings.value("TrackerControl.Use_Gain_Sched", false).toBool();
    settings_store.trackerCtl.useFastBrake =
        settings.value("TrackerControl.Use_Fast_Brake", false).toBool();
    settings_store.trackerCtl.useLossDrift =
        settings.value("TrackerControl.Use_Loss_Drift", false).toBool();
    // Мягкий deadband по пиксельной ошибке рамки: по умолчанию выключен,
    // поэтому старый конфиг получает байт-в-байт прежнее поведение.
    settings_store.trackerCtl.useHoldDeadband =
        settings.value("TrackerControl.Use_Hold_Deadband", false).toBool();
    settings_store.trackerCtl.holdDeadbandPx =
        qBound(0, settings.value("TrackerControl.Hold_Deadband_Px", 10).toInt(), 100);

    // Диагональные сценарии автотюнера: по умолчанию выключены.
    settings_store.trackerCtl.diagonalAutotune =
            settings.value("TrackerControl.Diagonal_Autotune", false).toBool();
    // Трапецеидальное перемещение (CONTROL_TRACKING): по умолчанию выключено.
    settings_store.trackerCtl.useTrapezoid =
            settings.value("TrackerControl.Use_Trapezoid", false).toBool();
    settings_store.trackerCtl.trapAccelYaw =
            static_cast<float>(qBound(10.0, settings.value("TrackerControl.Trap_Accel_Yaw", 200.0).toDouble(), 2000.0));
    settings_store.trackerCtl.trapAccelPitch =
            static_cast<float>(qBound(10.0, settings.value("TrackerControl.Trap_Accel_Pitch", 200.0).toDouble(), 2000.0));

    // Дефолты: TV 58.1°…0.19°, TPV(IR) 26.99°…2.75°.
    // Base Kp X=2.5 / Y=1.25 — эквивалент старого контура (Kp 0.05/0.025 × kW −50).
    struct TrackerCtlDefaults {
        const char *name;
        float wideFov;
        float teleFov;
        float kpX;
        float kpY;
    };
    static const TrackerCtlDefaults tcDef[2] = {
        { "TV",  58.1f,  0.19f, 2.5f, 1.25f },
        { "TPV", 26.99f, 2.75f, 2.5f, 1.25f },
    };
    static const char *tcAxName[2] = { "X", "Y" };

    for (int ch = 0; ch < 2; ++ch) {
        ChannelCtlCfg &c = settings_store.trackerCtl.Channel[ch];
        const QString p = QString("TrackerControl.%1.").arg(tcDef[ch].name);

        c.Wide.FovVal = settings.value(p + "Wide.FovVal", tcDef[ch].wideFov).toFloat();
        c.Tele.FovVal = settings.value(p + "Tele.FovVal", tcDef[ch].teleFov).toFloat();

        for (int ax = 0; ax < 2; ++ax) {
            const QString pa = p + tcAxName[ax] + ".";
            c.Axis[ax].Kp     = settings.value(pa + "Kp",     ax == 0 ? tcDef[ch].kpX : tcDef[ch].kpY).toFloat();
            c.Axis[ax].Ki     = settings.value(pa + "Ki",     0.0f).toFloat();
            c.Axis[ax].Kd     = settings.value(pa + "Kd",     0.0f).toFloat();
            c.Axis[ax].ILim   = settings.value(pa + "ILim",   1.0f).toFloat();
            c.Axis[ax].OutLim = settings.value(pa + "OutLim", 20.0f).toFloat();

            // ── Преобразование оси команда→PID + запрещённые зоны (1.2) ──
            // ТЗ: X = горизонталь/курс, БЕЗ остановов. Дефолт X расширен до
            // рабочего диапазона 0x3C (|yaw|<=359°), чтобы исполнитель не
            // противоречил валидации команды. Y/Z = вертикаль/тангаж, С
            // остановами: дефолт по-прежнему ±90°. Явные ключи конфига имеют
            // приоритет — старые конфиги с X=-90..90 сохраняют своё поведение.
            const float defMinDeg = -180.0f;
            const float defMaxDeg =  180.0f;
            AxisTransformCfg &xf = c.Transform[ax];
            xf.scale  = static_cast<float>(qBound(0.01, settings.value(pa + "Scale", 1.0).toDouble(), 100.0));
            xf.invert = settings.value(pa + "Invert", false).toBool();
            xf.minDeg = static_cast<float>(qBound(-360.0, settings.value(pa + "MinDeg", defMinDeg).toDouble(), 360.0));
            xf.maxDeg = static_cast<float>(qBound(-360.0, settings.value(pa + "MaxDeg", defMaxDeg).toDouble(), 360.0));
            if (!(xf.minDeg < xf.maxDeg)) {
                qWarning() << "[CFG]" << pa << "MinDeg/MaxDeg invalid (" << xf.minDeg
                           << "/" << xf.maxDeg << ") → fallback" << defMinDeg << ".." << defMaxDeg;
                xf.minDeg = defMinDeg;
                xf.maxDeg = defMaxDeg;
            }
            const QString rawZones = settings.value(pa + "Forbidden_Zones", QString()).toString();
            xf.forbiddenZones = parseForbiddenZones(rawZones, xf.minDeg, xf.maxDeg,
                                                    xf.forbiddenRanges);
            if (!rawZones.trimmed().isEmpty() && xf.forbiddenRanges.isEmpty())
                qWarning() << "[CFG]" << pa << "Forbidden_Zones has no valid zones — ignored";
            if (xf.scale != 1.0f || xf.invert || xf.minDeg != defMinDeg || xf.maxDeg != defMaxDeg ||
                !xf.forbiddenRanges.isEmpty()) {
                qDebug() << "[CFG] AxisTransform" << pa << "scale=" << xf.scale
                         << "invert=" << xf.invert << "limits=" << xf.minDeg << ".." << xf.maxDeg
                         << "forbidden=" << xf.forbiddenZones;
            }

            FovPointCfg *fovPts[2] = { &c.Wide, &c.Tele };
            static const char *tcFovName[2] = { "Wide.", "Tele." };
            for (int f = 0; f < 2; ++f) {
                const QString pf = p + tcFovName[f] + tcAxName[ax] + ".";
                fovPts[f]->kKp    = settings.value(pf + "kKp",    1.0f).toFloat();
                fovPts[f]->kKi    = settings.value(pf + "kKi",    1.0f).toFloat();
                fovPts[f]->kKd    = settings.value(pf + "kKd",    1.0f).toFloat();
                fovPts[f]->kKiLim = settings.value(pf + "kKiLim", 1.0f).toFloat();
            }
        }
    }

    // ================================================================
    // SetPos (1.1): три НЕЗАВИСИМЫХ предела виртуального S-профиля.
    // Ключи config-only: AUTOTRACK-пакет остаётся ровно 136 байт /
    // version 2, по проводу (0x36/0x37) они НЕ передаются. 3-й float
    // команды 0x3C (jerkScale) масштабирует ТОЛЬКО maxJerk.
    // Дефолты берём из MotionProfileConfig — при отсутствии ключей
    // поведение профиля прежнее.
    // ================================================================
    {
        const MotionProfileConfig def{};
        settings_store.setPos.maxSpeed = positiveLimit(settings, "SetPos.MaxSpeed", def.maxSpeed);
        settings_store.setPos.maxAccel = positiveLimit(settings, "SetPos.MaxAccel", def.maxAccel);
        settings_store.setPos.maxJerk  = positiveLimit(settings, "SetPos.MaxJerk",  def.maxJerk);
        settings_store.setPos.useLegacyPid =
            settings.value("SetPos.Use_Legacy_PID", false).toBool();
        settings_store.setPos.useSmoothRef2 =
            settings.value("SetPos.Use_Smooth_Ref2", false).toBool();
        qDebug() << "[CFG] SetPos limits (config-only, NOT in AUTOTRACK packet):"
                 << "MaxSpeed=" << settings_store.setPos.maxSpeed
                 << "MaxAccel=" << settings_store.setPos.maxAccel
                 << "MaxJerk=" << settings_store.setPos.maxJerk
                 << "UseLegacyPID=" << settings_store.setPos.useLegacyPid;
    }

    // ================================================================
    // AUTOTUNE → SETPOS: сохранённая пара усилений (config-only).
    // Ключи Autotune.* НЕ входят в AUTOTRACK-пакет (136 байт / version 2).
    // Default (Valid=false) = «пары нет» → SETPOS работает с конфигными
    // TrackerControl.TV.* усилениями, как до автонастройки.
    //
    // ВАЖНО (разрыв зацикленности): чтение Autotune.* НЕ зависит от
    // PlatformModel.Valid и от того, запускалась ли идентификация. Даже когда
    // модель не сертифицирована и старт автотюнера запрещён гейтом в
    // GyroPlatformHandler, уже сохранённая пара остаётся в settings_store и
    // доступна SETPOS через restoreAutotuneGains(). Settingsmanager пару
    // флагом модели НЕ блокирует ни при чтении, ни при записи.
    // ================================================================
    {
        AutotuneGainsCfg &ag = settings_store.autotuneGains;
        ag = AutotuneGainsCfg{};
        // Отсутствующий ключ = автотюн разрешён (прежнее поведение).
        ag.enabled = settings.value("Autotune.Enabled", true).toBool();
        if (settings.value("Autotune.Valid", false).toBool()) {
            ag.kpYaw   = settings.value("Autotune.KpYaw",   0.0).toFloat();
            ag.kdYaw   = settings.value("Autotune.KdYaw",   0.0).toFloat();
            ag.kpPitch = settings.value("Autotune.KpPitch", 0.0).toFloat();
            ag.kdPitch = settings.value("Autotune.KdPitch", 0.0).toFloat();
            // Отсутствующий ключ = рабочий режим по умолчанию (включён).
            ag.useVelocityDamping = settings.value("Autotune.UseVelocityDamping", true).toBool();
            if (!validAutotuneGains(ag.kpYaw, ag.kdYaw, ag.kpPitch, ag.kdPitch)) {
                qWarning() << "[CFG] Autotune.* gains invalid (non-finite/out of range)"
                           << ag.kpYaw << ag.kdYaw << ag.kpPitch << ag.kdPitch
                           << "→ ignore saved pair (SETPOS uses config gains)";
                const bool enabledKept = ag.enabled;
                ag = AutotuneGainsCfg{};
                ag.enabled = enabledKept;
            } else {
                ag.valid = true;
            }
        }
        if (savedAutotuneGainsUsable(ag)) {
            qInfo() << "[CFG] AUTOTUNE gains restored for SETPOS:"
                    << "yaw Kp" << ag.kpYaw << "Kd" << ag.kdYaw
                    << "pitch Kp" << ag.kpPitch << "Kd" << ag.kdPitch
                    << "UseVelocityDamping" << ag.useVelocityDamping;
            if (!settings.value("PlatformModel.Valid", false).toBool())
                qInfo() << "[CFG] saved AUTOTUNE pair kept with PlatformModel.Valid=false"
                        << "(SETPOS uses it; autotune START may be gated separately)";
        }
    }

    // ================================================================
    // PLATFORM MODEL (config-only). Valid=false ⇒ демон performs the
    // identification cycle at startup; true ⇒ values are loaded as-is.
    // AUTOTRACK-пакет 136 байт / version 2 НЕ расширяется.
    // ================================================================
    {
        PlatformModelCfg &pm = settings_store.platformModel;
        pm = PlatformModelCfg{};
        pm.valid = settings.value("PlatformModel.Valid", false).toBool();
        auto num = [&settings](const char *key, double fallback) {
            bool ok = false;
            const double v = settings.value(QString::fromLatin1(key), fallback).toDouble(&ok);
            return (ok && std::isfinite(v)) ? v : fallback;
        };
        auto flag = [&settings](const char *key) {
            return settings.value(QString::fromLatin1(key), false).toBool();
        };
        auto cnt = [&settings](const char *key) {
            return qBound(0, settings.value(QString::fromLatin1(key), 0).toInt(), 1000000);
        };
        pm.dtMs       = num("PlatformModel.Dt_Ms", 20.0);
        pm.quantDeg   = num("PlatformModel.Quant_Deg", 0.00067);
        pm.delayMs    = num("PlatformModel.Delay_Ms", 100.0);
        pm.tauMs      = num("PlatformModel.Tau_Ms", 60.0);
        pm.resHz      = num("PlatformModel.Res_Hz", 4.0);
        pm.zeta       = num("PlatformModel.Zeta", 0.3);
        pm.biasYaw    = num("PlatformModel.Bias_Yaw", 0.627131);
        pm.biasPitch  = num("PlatformModel.Bias_Pitch", -0.307684);
        pm.crossCoupling = num("PlatformModel.Cross_Coupling", 0.0);
        pm.dir        = num("PlatformModel.Dir", 1.0);
        pm.vmaxDegS   = num("PlatformModel.Vmax_DegS", 30.0);
        pm.statusPollMs  = num("PlatformModel.Status_Poll_Ms", 16.0);
        pm.statusReplyMs = num("PlatformModel.Status_Reply_Ms", 16.0);
        pm.accelDegS2 = num("PlatformModel.Accel_DegS2", 200.0);
        pm.slewDegS   = num("PlatformModel.Slew_DegS", 30.0);
        pm.dtMeasured       = flag("PlatformModel.Dt_Measured");
        pm.quantMeasured    = flag("PlatformModel.Quant_Measured");
        pm.delayMeasured    = flag("PlatformModel.Delay_Measured");
        pm.tauMeasured      = flag("PlatformModel.Tau_Measured");
        pm.resMeasured      = flag("PlatformModel.Res_Measured");
        pm.zetaMeasured     = flag("PlatformModel.Zeta_Measured");
        pm.biasYawMeasured  = flag("PlatformModel.Bias_Yaw_Measured");
        pm.biasPitchMeasured= flag("PlatformModel.Bias_Pitch_Measured");
        pm.crossMeasured    = flag("PlatformModel.Cross_Measured");
        pm.dirMeasured      = flag("PlatformModel.Dir_Measured");
        pm.vmaxMeasured     = flag("PlatformModel.Vmax_Measured");
        pm.delayN = cnt("PlatformModel.Delay_N");
        pm.tauN = cnt("PlatformModel.Tau_N");
        pm.resN = cnt("PlatformModel.Res_N");
        pm.biasN = cnt("PlatformModel.Bias_N");
        pm.dirN = cnt("PlatformModel.Dir_N");
        pm.vmaxN = cnt("PlatformModel.Vmax_N");
        pm.reason = settings.value("PlatformModel.Reason", "").toString().toStdString();
        pm.source = settings.value("PlatformModel.Source", "").toString().toStdString();
        pm.generatedUtc = settings.value("PlatformModel.Generated_Utc", "").toString().toStdString();
        syncPlatformModelFields(pm);
        if (pm.valid)
            qInfo() << "[PLATFORM_ID] loaded from config.ini, valid=true, skip auto-cycle"
                    << "delayMs=" << pm.delayMs << "tauMs=" << pm.tauMs
                    << "vmax=" << pm.vmaxDegS;
        else
            qInfo() << "[PLATFORM_ID] PlatformModel.Valid=false → auto-cycle scheduled";
    }

    // ================================================================
    // TV Cam
    // ================================================================
    settings_store.tv_cam_en             = settings.value("TVCam.TV_Cam_Enable", true).toBool();
    settings_store.tv_cam_width          = settings.value("TVCam.TV_Cam_Width", 1920).toInt();
    settings_store.tv_cam_height         = settings.value("TVCam.TV_Cam_Height", 1080).toInt();
    settings_store.tv_cam_timeout        = settings.value("TVCam.TV_Cam_Timeout", 15000).toInt();
    settings_store.tv_cam_video_device   = settings.value("TVCam.TV_Cam_Device", "/dev/video0").toString();
    settings_store.tv_cam_bpp            = settings.value("TVCam.TV_Cam_BytesPerPixel", 3).toInt();
    settings_store.tv_cam_flip_180       = settings.value("TVCam.TV_Cam_Flip_180", false).toBool();

    settings_store.tv_cam_uart_port      = settings.value("TVCam.TV_UART_Device", "/dev/ttyS9").toString();
    settings_store.tv_cam_uart_baudrate  = settings.value("TVCam.TV_UART_Baudrate", 115200).toInt();

    settings_store.tv_cam_enc_mode       = settings.value("TVCam.TV_Cam_Enc_Mode", "cbr").toString();
    settings_store.tv_cam_enc_target_bps = settings.value("TVCam.TV_Cam_Enc_BPS", 2000000).toInt();
    settings_store.tv_cam_target_fps     = settings.value("TVCam.TV_Cam_Target_FPS", 25).toInt();
    // Уровни 2D/3D-шумоподавления EV9500M: 0..5, по умолчанию 3.
    // -1 = не отправлять команду при подключении (полностью отключить).
    settings_store.tv_cam_2dnr           = qBound(-1, settings.value("TVCam.TV_Cam_2DNR", 3).toInt(), 5);
    settings_store.tv_cam_3dnr           = qBound(-1, settings.value("TVCam.TV_Cam_3DNR", 3).toInt(), 5);
    // Wide-D по умолчанию ВЫКЛЮЧЕН.
    settings_store.tv_cam_wide_d_en      = settings.value("TVCam.TV_Cam_WideD_Enable", false).toBool();

    settings_store.platform_trace_speed_cmd =
        settings.value("GyroPlatform.Trace_Speed_Cmd", false).toBool();

    // ================================================================
    // IR Cam
    // ================================================================
    settings_store.ir_cam_en             = settings.value("IRCam.IR_Cam_Enable", true).toBool();
    // Термостабилизация ИК-камеры (кулер на Говин): по умолчанию разрешена.
    settings_store.ir_cam_thermo_en      = settings.value("IRCam.IR_Cam_Thermo_Enable", true).toBool();
    settings_store.ir_cam_width          = settings.value("IRCam.IR_Cam_Width", 640).toInt();
    settings_store.ir_cam_height         = settings.value("IRCam.IR_Cam_Height", 512).toInt();
    settings_store.ir_cam_timeout        = settings.value("IRCam.IR_Cam_Timeout", 15000).toInt();
    settings_store.ir_cam_video_device   = settings.value("IRCam.IR_Cam_Device", "/dev/video11").toString();
    settings_store.ir_cam_isp_video_device = settings.value("IRCam.IR_Cam_ISP_Device", "/dev/video31").toString();
    settings_store.ir_cam_bpp            = settings.value("IRCam.IR_Cam_BytesPerPixel", 2).toInt();
    settings_store.ir_cam_flip_180       = settings.value("IRCam.IR_Cam_Flip_180", false).toBool();

    settings_store.ir_cam_uart_port      = settings.value("IRCam.IR_UART_Device", "/dev/ttyS8").toString();
    settings_store.ir_cam_uart_baudrate  = settings.value("IRCam.IR_UART_Baudrate", 115200).toInt();
    settings_store.ir_cam_period         = settings.value("IRCam.IR_ExpPeriod", 92600).toInt();
    settings_store.ir_cam_exp            = settings.value("IRCam.IR_Exp", 70000).toInt();
    settings_store.ir_cam_gpol           = settings.value("IRCam.IR_GPOL", 870.0).toDouble();

    settings_store.ir_cam_enc_mode       = settings.value("IRCam.IR_Cam_Enc_Mode", "cbr").toString();
    settings_store.ir_cam_enc_target_bps = settings.value("IRCam.IR_Cam_Enc_BPS", 5000000).toInt();
    settings_store.ir_cam_target_fps     = settings.value("IRCam.IR_Cam_Target_FPS", 25).toInt();

    // ================================================================
    // Camera watchdog / first-frame check
    // ================================================================
    settings_store.tv_cam_first_frame_timeout_ms = qBound(1000,  settings.value("CameraCheck.TV_First_Frame_Timeout_MS", 7000).toInt(), 60000);
    settings_store.ir_cam_first_frame_timeout_ms = qBound(1000,  settings.value("CameraCheck.IR_First_Frame_Timeout_MS", 2000).toInt(), 60000);
    settings_store.cam_frame_retry_timeout_ms    = qBound(500,   settings.value("CameraCheck.Frame_Retry_Timeout_MS", 2000).toInt(), 30000);
    settings_store.cam_frame_restart_count       = qBound(0,     settings.value("CameraCheck.Restart_Count", 3).toInt(), 10);

    // ================================================================
    // IR Lens
    // ================================================================
    settings_store.ir_lens_uart_port     = settings.value("IRLens.UART_Device", "/dev/ttyS0").toString();
    settings_store.ir_lens_uart_baudrate = settings.value("IRLens.UART_Baudrate", 19200).toInt();

    // ================================================================
    // LDC20I
    // ================================================================
    settings_store.ldc_uart_port         = settings.value("LDC20I.UART_Device", "/dev/ttyS7").toString();
    settings_store.ldc_uart_baudrate     = settings.value("LDC20I.UART_Baudrate", 115200).toInt();

    // ================================================================
    // GyroPlatform
    // ================================================================
    settings_store.m_gyroPlatform_uartPort             = settings.value("GyroPlatform.UART_Device", "/dev/ttyS1").toString();
    settings_store.m_gyroPlatform_uartDebug            = settings.value("GyroPlatform.UART_Debug", false).toBool();
    settings_store.m_gyroPlatform_deviceId             = settings.value("GyroPlatform.DeviceId", 1u).toUInt();
    settings_store.m_gyroPlatform_compensateGyroDrift  = settings.value("GyroPlatform.CompensateGyroDrift", false).toBool();
    settings_store.m_gyroPlatform_yawGyroDrift         = settings.value("GyroPlatform.YawGyroDrift", -0.355f).toFloat();
    settings_store.m_gyroPlatform_pitchGyroDrift       = settings.value("GyroPlatform.PitchGyroDrift", -0.530f).toFloat();
    settings_store.m_gyroPlatform_zero_x_offset        = settings.value("GyroPlatform.ZeroXOffset", 0.0f).toFloat();
    settings_store.m_gyroPlatform_zero_z_offset        = settings.value("GyroPlatform.ZeroZOffset", 0.0f).toFloat();
    // Период опроса статуса ГСП: 50 мс = 20 Гц (10..1000 мс).
    settings_store.m_gyroPlatform_statusPollMs =
            qBound(10, settings.value("GyroPlatform.Status_Poll_MS", 50).toInt(), 1000);
    // Таймаут ожидания ответа: 30 мс (5..500 мс). Старый конфиг без ключей
    // по-прежнему получает 50/30 — дефолты не менялись.
    const int rawResponseTimeoutMs = settings.value("GyroPlatform.Response_Timeout_MS", 30).toInt();
    settings_store.m_gyroPlatform_responseTimeoutMs = qBound(5, rawResponseTimeoutMs, 500);

    // Инвариант timeout < Status_Poll_MS был СЛИШКОМ жёстким: 57-Б STATUS-кадр
    // на 115200 8N1 занимает ~5 мс в эфире плюс ~4 перехода event-loop. При
    // poll=16 мс старый кламп давал максимум 15 мс, а на борту стоит 10 мс —
    // пропуск ответа стоил timeout + m_attemptTimer(30 мс) ≈ 41 мс.
    // Разрешаем перекрытие до poll + 20 мс (13/15 мс для экспериментов) с
    // предупреждением; верхняя граница 500 мс остаётся, всё выше poll+20 режется.
    const int maxOverlapMs = 20;
    const int maxTimeoutMs = qMin(500, settings_store.m_gyroPlatform_statusPollMs + maxOverlapMs);
    const int timeoutMs = settings_store.m_gyroPlatform_responseTimeoutMs;
    if (timeoutMs > maxTimeoutMs) {
        qWarning() << "[CFG] GyroPlatform.Response_Timeout_MS=" << timeoutMs
                   << "> Status_Poll_MS +" << maxOverlapMs << "ms (" << maxTimeoutMs
                   << ") → clamp to" << maxTimeoutMs;
        settings_store.m_gyroPlatform_responseTimeoutMs = maxTimeoutMs;
    } else if (timeoutMs >= settings_store.m_gyroPlatform_statusPollMs) {
        qWarning() << "[CFG] GyroPlatform.Response_Timeout_MS=" << timeoutMs
                   << ">= Status_Poll_MS=" << settings_store.m_gyroPlatform_statusPollMs
                   << "— experimental overlap (allowed up to +" << maxOverlapMs
                   << "ms); watch for STATUS retries";
    }
    // Сводная строка для лога: сразу видно, с какими таймингами стартует ГСП.
    // Status_Retry_MS пока НЕ читается из конфига — 30 мс захардкожены в
    // DeviceCommunicator (зарезервированный ключ см. AUTOTUNE_NEXT_STEPS.md).
    qDebug() << "[CFG] GyroPlatform timings: Status_Poll_MS="
             << settings_store.m_gyroPlatform_statusPollMs
             << "Response_Timeout_MS=" << settings_store.m_gyroPlatform_responseTimeoutMs
             << "Status_Retry_MS=30 (hardcoded; config key reserved)";
}

void SettingsManager::saveGyroDrift(float yawGyroDrift, float pitchGyroDrift, bool compensate)
{
    // Единая точка записи дрейфа: память — сразу, все три ключа одним пакетом
    // в общую очередь; fsync/rename делает единственный поток сохранения.
    settings_store.m_gyroPlatform_yawGyroDrift        = yawGyroDrift;
    settings_store.m_gyroPlatform_pitchGyroDrift      = pitchGyroDrift;
    settings_store.m_gyroPlatform_compensateGyroDrift = compensate;

    enqueueSave(QList<QPair<QString, QVariant>>{
                    {"GyroPlatform.YawGyroDrift",        yawGyroDrift},
                    {"GyroPlatform.PitchGyroDrift",      pitchGyroDrift},
                    {"GyroPlatform.CompensateGyroDrift", compensate}});

    qDebug() << "[GYRO] saveGyroDrift →" << settings_file_name
             << "yaw=" << yawGyroDrift << "pitch=" << pitchGyroDrift
             << "compensate=" << compensate;
}

void SettingsManager::saveGyroCalibration(float yawDrift, float pitchDrift)
{
    // Память обновляем сразу, запись полей — через общую очередь потоков сохранения
    // (тот же путь, что zero-offset: комментарии config.ini не трогаются, fsync
    // выполняется в отдельном потоке).
    settings_store.m_gyroPlatform_yawGyroDrift   = yawDrift;
    settings_store.m_gyroPlatform_pitchGyroDrift = pitchDrift;

    enqueueSave(QList<QPair<QString, QVariant>>{
                    {"GyroPlatform.YawGyroDrift",   yawDrift},
                    {"GyroPlatform.PitchGyroDrift", pitchDrift}});

    qDebug() << "[GYRO] saveGyroCalibration queued yaw=" << yawDrift
             << "pitch=" << pitchDrift;
}

void SettingsManager::saveGspZeroXOffset(float offset)
{
    // Сохраняем число КАК ПРИШЛО — без циклических преобразований.
    // Вся нормализация угла происходит только при формировании телеметрии.
    settings_store.m_gyroPlatform_zero_x_offset = offset;
    enqueueSave("GyroPlatform.ZeroXOffset", offset);
    qDebug() << "[GSP] saveGspZeroXOffset" << offset << "queued";
}

void SettingsManager::saveGspZeroZOffset(float offset)
{
    settings_store.m_gyroPlatform_zero_z_offset = offset;
    enqueueSave("GyroPlatform.ZeroZOffset", offset);
    qDebug() << "[GSP] saveGspZeroZOffset" << offset << "queued";
}

void SettingsManager::writeAllSettings()
{
    // Весь набор ключей — ОДИН пакет в единой очереди: файл читается/пишется
    // один раз, а не по разу на каждый ключ. Никакого QSettings::sync() здесь
    // больше нет (он переписывал конфиг целиком и терял комментарии).
    QList<QPair<QString, QVariant>> batch;
    auto writeSetting = [&batch](const QString &key, const QVariant &value) {
        batch.append(qMakePair(key, value));
    };

    // --- Network ---
    writeSetting("Network.IP_Edge2",          settings_store.ip_dev);
    writeSetting("Network.IP_HostPC",         settings_store.ip_host);
    writeSetting("Network.IP_Telemetry",      settings_store.ip_telemetry);
    // ВАЖНО: ключи соответствуют loadSettings():
    //   UDP_Port_Edge2 ↔ udp_port_host, UDP_Port_HostPC ↔ udp_port_dev.
    // Ранее стояла перестановка — writeAllSettings() менял порты местами.
    writeSetting("Network.UDP_Port_Edge2",    settings_store.udp_port_host);
    writeSetting("Network.Telemetry_Period_MS", settings_store.telemetry_period_ms);
    writeSetting("Network.UDP_Port_HostPC",   settings_store.udp_port_dev);
    writeSetting("Network.CtrlAutoCalibPort", settings_store.ctrlAutoCalibPort);

    // --- MPEG-TS general ---
    writeSetting("MPEG-TS.Enable",            settings_store.mpeg_ts_en);
    writeSetting("MPEG-TS.Telemetry_Enable",  settings_store.mpeg_ts_telemetry_en);
    writeSetting("Network.UDP_Telemetry_Enable", settings_store.udp_telemetry_mode);
    writeSetting("MPEG-TS.UDP_Port",          settings_store.mpeg_ts_port);
    writeSetting("MPEG-TS.Diag_Logs",         settings_store.mpeg_ts_diag_logs);
    writeSetting("MPEG-TS.Encoder_Plugin",    settings_store.mpeg_ts_encoder_plugin);
    writeSetting("Telemetry.Angle_Mode",      settings_store.telemetry_angle_mode);

    // --- MPEG-TS SRT ---
    writeSetting("MPEG-TS.SRT.Use_SRT",           settings_store.mpeg_ts_use_srt);
    writeSetting("MPEG-TS.SRT.Latency_MS",        settings_store.mpeg_ts_srt_latency_ms);
    writeSetting("MPEG-TS.SRT.TLPKTDROP",         settings_store.mpeg_ts_srt_tlpktdrop);
    writeSetting("MPEG-TS.SRT.TS_Packet_Count",   settings_store.mpeg_ts_srt_ts_packet_count);

    // --- MPEG-TS SRT FEC ---
    // Исправлен ключ: было writeSetting("1", …) — Enabled не сохранялся.
    writeSetting("MPEG-TS.SRT.FEC.Enabled",   settings_store.mpeg_ts_srt_fec_enabled);
    writeSetting("MPEG-TS.SRT.FEC.Cols",          settings_store.mpeg_ts_srt_fec_cols);
    writeSetting("MPEG-TS.SRT.FEC.Rows",          settings_store.mpeg_ts_srt_fec_rows);
    writeSetting("MPEG-TS.SRT.FEC.Layout",        settings_store.mpeg_ts_srt_fec_layout);
    writeSetting("MPEG-TS.SRT.FEC.ARQ",           settings_store.mpeg_ts_srt_fec_arq);

    // --- TrackerControl (vdb_vrt_tracker_adapter) ---
    writeSetting("TrackerControl.Use_Adapter",    settings_store.trackerCtl.useAdapter);
    writeSetting("TrackerControl.Step_MS",        settings_store.trackerCtl.stepMs);
    writeSetting("TrackerControl.Autotune_Period_MS", settings_store.trackerCtl.autotunePeriodMs);
    writeSetting("TrackerControl.Tracker_FPS",    settings_store.trackerCtl.trackerFps);
    // Экспериментальные режимы скорости/точности реакции.
    writeSetting("TrackerControl.Use_Dt_PID",        settings_store.trackerCtl.useDtPid);
    writeSetting("TrackerControl.Use_Velocity_FF",   settings_store.trackerCtl.useVelocityFF);
    writeSetting("TrackerControl.Use_TwoDOF",        settings_store.trackerCtl.useTwoDof);
    writeSetting("TrackerControl.Event_Driven_Step", settings_store.trackerCtl.eventDrivenStep);
    writeSetting("TrackerControl.Poll_Fast_MS",      settings_store.trackerCtl.pollFastMs);
    writeSetting("TrackerControl.Slew_Limit",        settings_store.trackerCtl.slewLimit);
    writeSetting("TrackerControl.Use_Track_Lead_Brake", settings_store.trackerCtl.useTrackLeadBrake);
    writeSetting("TrackerControl.Use_Gain_Sched", settings_store.trackerCtl.useGainSched);
    writeSetting("TrackerControl.Use_Fast_Brake", settings_store.trackerCtl.useFastBrake);
    writeSetting("TrackerControl.Use_Loss_Drift", settings_store.trackerCtl.useLossDrift);
    writeSetting("TrackerControl.Use_Hold_Deadband",  settings_store.trackerCtl.useHoldDeadband);
    writeSetting("TrackerControl.Hold_Deadband_Px",   settings_store.trackerCtl.holdDeadbandPx);
    writeSetting("TrackerControl.Diagonal_Autotune",  settings_store.trackerCtl.diagonalAutotune);
    writeSetting("TrackerControl.Use_Trapezoid",      settings_store.trackerCtl.useTrapezoid);
    writeSetting("TrackerControl.Trap_Accel_Yaw",     settings_store.trackerCtl.trapAccelYaw);
    writeSetting("TrackerControl.Trap_Accel_Pitch",   settings_store.trackerCtl.trapAccelPitch);
    {
        static const char *tcChName[2]  = { "TV", "TPV" };
        static const char *tcAxName[2]  = { "X", "Y" };
        static const char *tcFovName[2] = { "Wide", "Tele" };
        for (int ch = 0; ch < 2; ++ch) {
            const ChannelCtlCfg &c = settings_store.trackerCtl.Channel[ch];
            const QString p = QString("TrackerControl.%1.").arg(tcChName[ch]);
            writeSetting(p + "Wide.FovVal", c.Wide.FovVal);
            writeSetting(p + "Tele.FovVal", c.Tele.FovVal);
            for (int ax = 0; ax < 2; ++ax) {
                const QString pa = p + tcAxName[ax] + ".";
                writeSetting(pa + "Kp",     c.Axis[ax].Kp);
                writeSetting(pa + "Ki",     c.Axis[ax].Ki);
                writeSetting(pa + "Kd",     c.Axis[ax].Kd);
                writeSetting(pa + "ILim",   c.Axis[ax].ILim);
                writeSetting(pa + "OutLim", c.Axis[ax].OutLim);
                // Преобразование оси (1.2) — конфиг-ONLY, не в AUTOTRACK-пакете.
                const AxisTransformCfg &xf = c.Transform[ax];
                writeSetting(pa + "Scale",          xf.scale);
                writeSetting(pa + "Invert",         xf.invert);
                writeSetting(pa + "MinDeg",         xf.minDeg);
                writeSetting(pa + "MaxDeg",         xf.maxDeg);
                writeSetting(pa + "Forbidden_Zones", xf.forbiddenZones);
                const FovPointCfg *fovPts[2] = { &c.Wide, &c.Tele };
                for (int f = 0; f < 2; ++f) {
                    const QString pf = p + tcFovName[f] + "." + tcAxName[ax] + ".";
                    writeSetting(pf + "kKp",    fovPts[f]->kKp);
                    writeSetting(pf + "kKi",    fovPts[f]->kKi);
                    writeSetting(pf + "kKd",    fovPts[f]->kKd);
                    writeSetting(pf + "kKiLim", fovPts[f]->kKiLim);
                }
            }
        }
    }

    // --- SetPos (1.1): config-only, НЕ в AUTOTRACK-пакете (136 байт) ---
    writeSetting("SetPos.MaxSpeed", settings_store.setPos.maxSpeed);
    writeSetting("SetPos.MaxAccel", settings_store.setPos.maxAccel);
    writeSetting("SetPos.MaxJerk",  settings_store.setPos.maxJerk);
    writeSetting("SetPos.Use_Legacy_PID", settings_store.setPos.useLegacyPid);
    writeSetting("SetPos.Use_Smooth_Ref2", settings_store.setPos.useSmoothRef2);

    // --- AUTOTUNE → SETPOS: config-only, НЕ в AUTOTRACK-пакете ---
    // Полная перезапись не должна превратить испорченную/нулевую пару в
    // «валидную»: Kp=0 из REJECT-финала NEVER пишется как Autotune.Valid=1.
    // Запись НЕ зависит от PlatformModel.Valid — пара живёт отдельно от модели.
    {
        const AutotuneGainsCfg &ag = settings_store.autotuneGains;
        const bool pairOk = savedAutotuneGainsUsable(ag);
        writeSetting("Autotune.KpYaw",   pairOk ? ag.kpYaw   : 0.0f);
        writeSetting("Autotune.KdYaw",   pairOk ? ag.kdYaw   : 0.0f);
        writeSetting("Autotune.KpPitch", pairOk ? ag.kpPitch : 0.0f);
        writeSetting("Autotune.KdPitch", pairOk ? ag.kdPitch : 0.0f);
        writeSetting("Autotune.UseVelocityDamping", ag.useVelocityDamping);
        writeSetting("Autotune.Enabled", ag.enabled);
        writeSetting("Autotune.Valid",   pairOk);
    }

    // --- PLATFORM MODEL (config-only; NOT in the 136-byte AUTOTRACK packet) ---
    {
        const PlatformModelCfg &pm = settings_store.platformModel;
        writeSetting("PlatformModel.Valid",           pm.valid);
        writeSetting("PlatformModel.Dt_Ms",           pm.dtMs);
        writeSetting("PlatformModel.Quant_Deg",       pm.quantDeg);
        writeSetting("PlatformModel.Delay_Ms",        pm.delayMs);
        writeSetting("PlatformModel.Tau_Ms",          pm.tauMs);
        writeSetting("PlatformModel.Res_Hz",          pm.resHz);
        writeSetting("PlatformModel.Zeta",            pm.zeta);
        writeSetting("PlatformModel.Bias_Yaw",        pm.biasYaw);
        writeSetting("PlatformModel.Bias_Pitch",      pm.biasPitch);
        writeSetting("PlatformModel.Cross_Coupling",  pm.crossCoupling);
        writeSetting("PlatformModel.Dir",             pm.dir);
        writeSetting("PlatformModel.Vmax_DegS",       pm.vmaxDegS);
        writeSetting("PlatformModel.Status_Poll_Ms",  pm.statusPollMs);
        writeSetting("PlatformModel.Status_Reply_Ms", pm.statusReplyMs);
        writeSetting("PlatformModel.Accel_DegS2",     pm.accelDegS2);
        writeSetting("PlatformModel.Slew_DegS",       pm.slewDegS);
        writeSetting("PlatformModel.Dt_Measured",        pm.dtMeasured);
        writeSetting("PlatformModel.Quant_Measured",     pm.quantMeasured);
        writeSetting("PlatformModel.Delay_Measured",     pm.delayMeasured);
        writeSetting("PlatformModel.Tau_Measured",       pm.tauMeasured);
        writeSetting("PlatformModel.Res_Measured",       pm.resMeasured);
        writeSetting("PlatformModel.Zeta_Measured",      pm.zetaMeasured);
        writeSetting("PlatformModel.Bias_Yaw_Measured",  pm.biasYawMeasured);
        writeSetting("PlatformModel.Bias_Pitch_Measured",pm.biasPitchMeasured);
        writeSetting("PlatformModel.Cross_Measured",     pm.crossMeasured);
        writeSetting("PlatformModel.Dir_Measured",       pm.dirMeasured);
        writeSetting("PlatformModel.Vmax_Measured",      pm.vmaxMeasured);
        writeSetting("PlatformModel.Delay_N", pm.delayN);
        writeSetting("PlatformModel.Tau_N", pm.tauN);
        writeSetting("PlatformModel.Res_N", pm.resN);
        writeSetting("PlatformModel.Bias_N", pm.biasN);
        writeSetting("PlatformModel.Dir_N", pm.dirN);
        writeSetting("PlatformModel.Vmax_N", pm.vmaxN);
        writeSetting("PlatformModel.Reason", QString::fromStdString(pm.reason));
        writeSetting("PlatformModel.Source", QString::fromStdString(pm.source));
        writeSetting("PlatformModel.Generated_Utc", QString::fromStdString(pm.generatedUtc));
    }

    // --- TV Cam ---
    writeSetting("TVCam.TV_Cam_Enable",           settings_store.tv_cam_en);
    writeSetting("TVCam.TV_Cam_Width",            settings_store.tv_cam_width);
    writeSetting("TVCam.TV_Cam_Height",           settings_store.tv_cam_height);
    writeSetting("TVCam.TV_Cam_Timeout",          settings_store.tv_cam_timeout);
    writeSetting("TVCam.TV_Cam_Device",           settings_store.tv_cam_video_device);
    writeSetting("TVCam.TV_Cam_BytesPerPixel",    settings_store.tv_cam_bpp);
    writeSetting("TVCam.TV_Cam_Flip_180",         settings_store.tv_cam_flip_180);

    writeSetting("TVCam.TV_UART_Device",          settings_store.tv_cam_uart_port);
    writeSetting("TVCam.TV_UART_Baudrate",        settings_store.tv_cam_uart_baudrate);

    // ИСПРАВЛЕНО: было "IRCam.TV_Cam_Enc_*"
    writeSetting("TVCam.TV_Cam_Enc_Mode",         settings_store.tv_cam_enc_mode);
    writeSetting("TVCam.TV_Cam_Enc_BPS",          settings_store.tv_cam_enc_target_bps);
    writeSetting("TVCam.TV_Cam_Target_FPS",       settings_store.tv_cam_target_fps);
    writeSetting("TVCam.TV_Cam_2DNR",             settings_store.tv_cam_2dnr);
    writeSetting("TVCam.TV_Cam_3DNR",             settings_store.tv_cam_3dnr);
    writeSetting("TVCam.TV_Cam_WideD_Enable",     settings_store.tv_cam_wide_d_en);
    writeSetting("GyroPlatform.Trace_Speed_Cmd",  settings_store.platform_trace_speed_cmd);

    // --- IR Cam ---
    writeSetting("IRCam.IR_Cam_Enable",           settings_store.ir_cam_en);
    writeSetting("IRCam.IR_Cam_Thermo_Enable",    settings_store.ir_cam_thermo_en);
    writeSetting("IRCam.IR_Cam_Width",            settings_store.ir_cam_width);
    writeSetting("IRCam.IR_Cam_Height",           settings_store.ir_cam_height);
    writeSetting("IRCam.IR_Cam_Timeout",          settings_store.ir_cam_timeout);
    writeSetting("IRCam.IR_Cam_Device",           settings_store.ir_cam_video_device);
    writeSetting("IRCam.IR_Cam_ISP_Device",       settings_store.ir_cam_isp_video_device);
    writeSetting("IRCam.IR_Cam_BytesPerPixel",    settings_store.ir_cam_bpp);
    writeSetting("IRCam.IR_Cam_Flip_180",         settings_store.ir_cam_flip_180);

    writeSetting("IRCam.IR_UART_Device",          settings_store.ir_cam_uart_port);
    writeSetting("IRCam.IR_UART_Baudrate",        settings_store.ir_cam_uart_baudrate);
    writeSetting("IRCam.IR_ExpPeriod",            settings_store.ir_cam_period);
    writeSetting("IRCam.IR_Exp",                  settings_store.ir_cam_exp);
    writeSetting("IRCam.IR_GPOL",                 settings_store.ir_cam_gpol);

    writeSetting("IRCam.IR_Cam_Enc_Mode",         settings_store.ir_cam_enc_mode);
    writeSetting("IRCam.IR_Cam_Enc_BPS",          settings_store.ir_cam_enc_target_bps);
    writeSetting("IRCam.IR_Cam_Target_FPS",       settings_store.ir_cam_target_fps);

    // --- Camera watchdog / check ---
    writeSetting("CameraCheck.TV_First_Frame_Timeout_MS", settings_store.tv_cam_first_frame_timeout_ms);
    writeSetting("CameraCheck.IR_First_Frame_Timeout_MS", settings_store.ir_cam_first_frame_timeout_ms);
    writeSetting("CameraCheck.Frame_Retry_Timeout_MS",    settings_store.cam_frame_retry_timeout_ms);
    writeSetting("CameraCheck.Restart_Count",             settings_store.cam_frame_restart_count);

    // --- IR Lens ---
    writeSetting("IRLens.UART_Device",            settings_store.ir_lens_uart_port);
    writeSetting("IRLens.UART_Baudrate",          settings_store.ir_lens_uart_baudrate);

    // --- LDC20I ---
    writeSetting("LDC20I.UART_Device",            settings_store.ldc_uart_port);
    writeSetting("LDC20I.UART_Baudrate",          settings_store.ldc_uart_baudrate);

    // --- GyroPlatform ---
    writeSetting("GyroPlatform.UART_Device",              settings_store.m_gyroPlatform_uartPort);
    writeSetting("GyroPlatform.UART_Debug",               settings_store.m_gyroPlatform_uartDebug);
    writeSetting("GyroPlatform.DeviceId",                 settings_store.m_gyroPlatform_deviceId);
    writeSetting("GyroPlatform.CompensateGyroDrift",      settings_store.m_gyroPlatform_compensateGyroDrift);
    writeSetting("GyroPlatform.YawGyroDrift",             settings_store.m_gyroPlatform_yawGyroDrift);
    writeSetting("GyroPlatform.PitchGyroDrift",           settings_store.m_gyroPlatform_pitchGyroDrift);
    writeSetting("GyroPlatform.ZeroXOffset",              settings_store.m_gyroPlatform_zero_x_offset);
    writeSetting("GyroPlatform.ZeroZOffset",              settings_store.m_gyroPlatform_zero_z_offset);
    writeSetting("GyroPlatform.Status_Poll_MS",           settings_store.m_gyroPlatform_statusPollMs);
    writeSetting("GyroPlatform.Response_Timeout_MS",      settings_store.m_gyroPlatform_responseTimeoutMs);

    // Асинхронно: splitting/запись будет выполнена единственным потоком
    // сохранения; вызывающий поток (например, обработчик команды) не ждёт fsync.
    enqueueSave(batch, /*replaceAll=*/true);
}




void SettingsManager::writeSetting(const QString &key, const QVariant &variant)
{
    // Тот же путь, что у writeAllSettings() и save*(): никакого второго writer'а.
    enqueueSave(key, variant);
}

AxisTransform SettingsManager::axisTransformFromCfg(const AxisTransformCfg &cfg, int axis)
{
    AxisTransform t;
    t.scale  = (std::isfinite(cfg.scale) && cfg.scale > 0.0f) ? cfg.scale : 1.0f;
    t.invert = cfg.invert;
    t.minDeg = cfg.minDeg;
    t.maxDeg = cfg.maxDeg;
    // Внутренний диапазон остаётся знаковым (тесты/математика кратчайшего
    // пути). Пользовательский [0;360) приводится к нему на приёме команды.
    const float defMin = -180.0f;
    const float defMax =  180.0f;
    if (!std::isfinite(t.minDeg) || !std::isfinite(t.maxDeg) || !(t.minDeg < t.maxDeg)) {
        t.minDeg = defMin;
        t.maxDeg = defMax;
    }

    AxisTransform::Range zones[AxisTransform::kMaxForbidden] = {};
    int n = 0;
    for (const auto &z : cfg.forbiddenRanges) {
        if (n >= AxisTransform::kMaxForbidden) break;
        if (!std::isfinite(z.first) || !std::isfinite(z.second) || !(z.first < z.second)) continue;
        zones[n].lo = z.first;
        zones[n].hi = z.second;
        ++n;
    }
    t.setZones(zones, n);
    return t;
}

// ═══════════════════════════════════════════════════════════════════
//  Точечная запись параметров автомата сопровождения
// ═══════════════════════════════════════════════════════════════════
void SettingsManager::saveAutotrackParams()
{
    const auto &tc = settings_store.trackerCtl;
    QList<QPair<QString, QVariant>> batch;
    auto add = [&batch](const QString &k, const QVariant &v) {
        batch.append(qMakePair(k, v));
    };
    // ТВ
    add("TrackerControl.TV.X.Kp", tc.Channel[0].Axis[0].Kp);
    add("TrackerControl.TV.X.Ki", tc.Channel[0].Axis[0].Ki);
    add("TrackerControl.TV.X.Kd", tc.Channel[0].Axis[0].Kd);
    add("TrackerControl.TV.X.ILim", tc.Channel[0].Axis[0].ILim);
    add("TrackerControl.TV.X.OutLim", tc.Channel[0].Axis[0].OutLim);
    add("TrackerControl.TV.Y.Kp", tc.Channel[0].Axis[1].Kp);
    add("TrackerControl.TV.Y.Ki", tc.Channel[0].Axis[1].Ki);
    add("TrackerControl.TV.Y.Kd", tc.Channel[0].Axis[1].Kd);
    add("TrackerControl.TV.Y.ILim", tc.Channel[0].Axis[1].ILim);
    add("TrackerControl.TV.Y.OutLim", tc.Channel[0].Axis[1].OutLim);
    // ТПВ
    add("TrackerControl.TPV.X.Kp", tc.Channel[1].Axis[0].Kp);
    add("TrackerControl.TPV.X.Ki", tc.Channel[1].Axis[0].Ki);
    add("TrackerControl.TPV.X.Kd", tc.Channel[1].Axis[0].Kd);
    add("TrackerControl.TPV.X.ILim", tc.Channel[1].Axis[0].ILim);
    add("TrackerControl.TPV.X.OutLim", tc.Channel[1].Axis[0].OutLim);
    add("TrackerControl.TPV.Y.Kp", tc.Channel[1].Axis[1].Kp);
    add("TrackerControl.TPV.Y.Ki", tc.Channel[1].Axis[1].Ki);
    add("TrackerControl.TPV.Y.Kd", tc.Channel[1].Axis[1].Kd);
    add("TrackerControl.TPV.Y.ILim", tc.Channel[1].Axis[1].ILim);
    add("TrackerControl.TPV.Y.OutLim", tc.Channel[1].Axis[1].OutLim);
    // Преобразования осей (1.2). Конфиг-ONLY: AUTOTRACK-пакет 136 байт /
    // version 2 не расширяется, по проводу эти поля не передаются.
    {
        static const char *tcChName[2]  = { "TV", "TPV" };
        static const char *tcAxName[2]  = { "X", "Y" };
        for (int ch = 0; ch < 2; ++ch) {
            const QString p = QString("TrackerControl.%1.").arg(tcChName[ch]);
            for (int ax = 0; ax < 2; ++ax) {
                const QString pa = p + tcAxName[ax] + ".";
                const AxisTransformCfg &xf = tc.Channel[ch].Transform[ax];
                add(pa + "Scale",          xf.scale);
                add(pa + "Invert",         xf.invert);
                add(pa + "MinDeg",         xf.minDeg);
                add(pa + "MaxDeg",         xf.maxDeg);
                add(pa + "Forbidden_Zones", xf.forbiddenZones);
            }
        }
    }
    // FOV
    add("TrackerControl.TV.Wide.FovVal", tc.Channel[0].Wide.FovVal);
    add("TrackerControl.TV.Tele.FovVal", tc.Channel[0].Tele.FovVal);
    add("TrackerControl.TPV.Wide.FovVal", tc.Channel[1].Wide.FovVal);
    add("TrackerControl.TPV.Tele.FovVal", tc.Channel[1].Tele.FovVal);
    // Тайминги/ограничения
    add("TrackerControl.Slew_Limit", tc.slewLimit);
    add("TrackerControl.Use_Track_Lead_Brake", tc.useTrackLeadBrake);
    add("TrackerControl.Use_Gain_Sched", tc.useGainSched);
    add("TrackerControl.Use_Fast_Brake", tc.useFastBrake);
    add("TrackerControl.Use_Loss_Drift", tc.useLossDrift);
    add("TrackerControl.Use_Hold_Deadband", tc.useHoldDeadband);
    add("TrackerControl.Hold_Deadband_Px",  tc.holdDeadbandPx);
    add("TrackerControl.Step_MS", tc.stepMs);
    add("TrackerControl.Autotune_Period_MS", tc.autotunePeriodMs);
    add("TrackerControl.Poll_Fast_MS", tc.pollFastMs);
    add("TrackerControl.Tracker_FPS", tc.trackerFps);
    add("GyroPlatform.Status_Poll_MS", settings_store.m_gyroPlatform_statusPollMs);
    add("GyroPlatform.Response_Timeout_MS", settings_store.m_gyroPlatform_responseTimeoutMs);
    // Флаги
    add("TrackerControl.Use_Adapter", tc.useAdapter);
    add("TrackerControl.Use_Dt_PID", tc.useDtPid);
    add("TrackerControl.Use_Velocity_FF", tc.useVelocityFF);
    add("TrackerControl.Use_TwoDOF", tc.useTwoDof);
    add("TrackerControl.Event_Driven_Step", tc.eventDrivenStep);
    add("TrackerControl.Diagonal_Autotune", tc.diagonalAutotune);
    add("TrackerControl.Use_Trapezoid", tc.useTrapezoid);
    add("TrackerControl.Trap_Accel_Yaw", tc.trapAccelYaw);
    add("TrackerControl.Trap_Accel_Pitch", tc.trapAccelPitch);
    // SetPos (1.1): независимые пределы S-профиля. Config-only: AUTOTRACK-
    // пакет 136 байт / version 2 не расширяется, по проводу не уходят.
    add("SetPos.MaxSpeed", settings_store.setPos.maxSpeed);
    add("SetPos.MaxAccel", settings_store.setPos.maxAccel);
    add("SetPos.MaxJerk",  settings_store.setPos.maxJerk);
    add("SetPos.Use_Legacy_PID", settings_store.setPos.useLegacyPid);
    add("SetPos.Use_Smooth_Ref2", settings_store.setPos.useSmoothRef2);
    // НЕ clearing очередь: иначе точечный SAVE мог бы выбросить уже стоящие
    // в очереди записи калибровки дрейфа (saveGyroDrift/saveGyroCalibration).
    enqueueSave(batch, /*replaceAll=*/false);
}

// ═══════════════════════════════════════════════════════════════════
//  Устойчивое сохранение пары AUTOTUNE → SETPOS
// ═══════════════════════════════════════════════════════════════════
void SettingsManager::saveAutotuneResult(const AutotuneResult &result)
{
    // Единый предикат: valid=true при нулевой паре (REJECT на финале) НЕ
    // проходит и config.ini не трогает — Kp=0 не должен дойти до SETPOS.
    if (!validAutotuneResult(result)) {
        qWarning() << "[CFG] AUTOTUNE result rejected (valid=" << result.valid
                   << "Kp/Kd=" << result.kpYaw << result.kdYaw
                   << result.kpPitch << result.kdPitch
                   << ") → config.ini not touched"
                   << (result.valid && (result.kpYaw <= 0.0f || result.kpPitch <= 0.0f)
                       ? "(valid but zero Kp pair — REJECT final?)" : "");
        return;
    }

    AutotuneGainsCfg &ag = settings_store.autotuneGains;
    ag.kpYaw   = result.kpYaw;
    ag.kdYaw   = result.kdYaw;
    ag.kpPitch = result.kpPitch;
    ag.kdPitch = result.kdPitch;
    ag.useVelocityDamping = result.useVelocityDamping;
    ag.valid   = true;

    // Шесть ключей — один пакет в общую очередь записи: комментарии config.ini
    // сохраняются, fsync/rename делает единственный поток сохранения.
    enqueueSave(QList<QPair<QString, QVariant>>{
                    {"Autotune.KpYaw",   ag.kpYaw},
                    {"Autotune.KdYaw",   ag.kdYaw},
                    {"Autotune.KpPitch", ag.kpPitch},
                    {"Autotune.KdPitch", ag.kdPitch},
                    {"Autotune.UseVelocityDamping", ag.useVelocityDamping},
                    {"Autotune.Enabled", ag.enabled},
                    {"Autotune.Valid",   ag.valid}});

    qInfo() << "[AUTOTUNE] saved to" << settings_file_name
            << "yaw Kp" << ag.kpYaw << "Kd" << ag.kdYaw
            << "pitch Kp" << ag.kpPitch << "Kd" << ag.kdPitch
            << "UseVelocityDamping" << ag.useVelocityDamping
            << "(config-only; AUTOTRACK packet unchanged; independent of PlatformModel.Valid)";
}

// ═══════════════════════════════════════════════════════════════════════════
//  Честное сохранение модели платформы
// ═══════════════════════════════════════════════════════════════════════════
void SettingsManager::savePlatformModel(const PlatformIdentifier::Result &result)
{
    if (!result.valid) {
        // Никаких "PASS ради PASS": флаг остаётся false, следующий старт
        // повторит цикл. Уже сохранённые значения НЕ перезаписываются.
        qWarning() << "[PLATFORM_ID] result invalid (" << QString::fromStdString(result.reason)
                   << ") → PlatformModel.Valid stays false, config.ini untouched";
        return;
    }
    PlatformModelCfg &pm = settings_store.platformModel;
    pm.valid = true;
    pm.dtMs = result.dtMs.value;
    pm.quantDeg = result.quantDeg.value;
    pm.delayMs = result.delayMs.value;
    pm.tauMs = result.tauMs.value;
    pm.resHz = result.resHz.value;
    pm.zeta = result.zeta.value;
    pm.biasYaw = result.biasYaw.value;
    pm.biasPitch = result.biasPitch.value;
    pm.crossCoupling = result.crossCoupling.value;
    pm.dir = result.dir.value;
    pm.vmaxDegS = result.vmaxDegS.value;
    pm.statusPollMs = result.statusPollMs.value;
    pm.statusReplyMs = result.statusReplyMs.value;
    pm.accelDegS2 = result.accelDegS2.value;
    pm.slewDegS = result.slewDegS.value;
    pm.dtMeasured = result.dtMs.measured;
    pm.quantMeasured = result.quantDeg.measured;
    pm.delayMeasured = result.delayMs.measured;
    pm.tauMeasured = result.tauMs.measured;
    pm.resMeasured = result.resHz.measured;
    pm.zetaMeasured = result.zeta.measured;
    pm.biasYawMeasured = result.biasYaw.measured;
    pm.biasPitchMeasured = result.biasPitch.measured;
    pm.crossMeasured = result.crossCoupling.measured;
    pm.dirMeasured = result.dir.measured;
    pm.vmaxMeasured = result.vmaxDegS.measured;
    pm.delayN = result.delayMs.n;
    pm.tauN = result.tauMs.n;
    pm.resN = result.resHz.n;
    pm.biasN = result.biasYaw.n + result.biasPitch.n;
    pm.dirN = result.dir.n;
    pm.vmaxN = result.vmaxDegS.n;
    pm.reason = result.reason;
    pm.source = result.source;
    pm.generatedUtc = result.generatedUtc;
    syncPlatformModelFields(pm);
    // Per-field reason/source из честного результата идентификации.
    pm.delay.reason = result.delayMs.reason;
    pm.tau.reason = result.tauMs.reason;
    pm.res.reason = result.resHz.reason;
    pm.zetaF.reason = result.zeta.reason;
    pm.biasYawF.reason = result.biasYaw.reason;
    pm.biasPitchF.reason = result.biasPitch.reason;
    pm.vmax.reason = result.vmaxDegS.reason;
    pm.delay.source = result.delayMs.source;
    pm.tau.source = result.tauMs.source;
    pm.res.source = result.resHz.source;
    pm.zetaF.source = result.zeta.source;
    pm.vmax.source = result.vmaxDegS.source;

    QList<QPair<QString, QVariant>> batch;
    auto add = [&batch](const QString &k, const QVariant &v) {
        batch.append(qMakePair(k, v));
    };
    add("PlatformModel.Valid", pm.valid);
    add("PlatformModel.Dt_Ms", pm.dtMs);
    add("PlatformModel.Quant_Deg", pm.quantDeg);
    add("PlatformModel.Delay_Ms", pm.delayMs);
    add("PlatformModel.Tau_Ms", pm.tauMs);
    add("PlatformModel.Res_Hz", pm.resHz);
    add("PlatformModel.Zeta", pm.zeta);
    add("PlatformModel.Bias_Yaw", pm.biasYaw);
    add("PlatformModel.Bias_Pitch", pm.biasPitch);
    add("PlatformModel.Cross_Coupling", pm.crossCoupling);
    add("PlatformModel.Dir", pm.dir);
    add("PlatformModel.Vmax_DegS", pm.vmaxDegS);
    add("PlatformModel.Status_Poll_Ms", pm.statusPollMs);
    add("PlatformModel.Status_Reply_Ms", pm.statusReplyMs);
    add("PlatformModel.Accel_DegS2", pm.accelDegS2);
    add("PlatformModel.Slew_DegS", pm.slewDegS);
    add("PlatformModel.Dt_Measured", pm.dtMeasured);
    add("PlatformModel.Quant_Measured", pm.quantMeasured);
    add("PlatformModel.Delay_Measured", pm.delayMeasured);
    add("PlatformModel.Tau_Measured", pm.tauMeasured);
    add("PlatformModel.Res_Measured", pm.resMeasured);
    add("PlatformModel.Zeta_Measured", pm.zetaMeasured);
    add("PlatformModel.Bias_Yaw_Measured", pm.biasYawMeasured);
    add("PlatformModel.Bias_Pitch_Measured", pm.biasPitchMeasured);
    add("PlatformModel.Cross_Measured", pm.crossMeasured);
    add("PlatformModel.Dir_Measured", pm.dirMeasured);
    add("PlatformModel.Vmax_Measured", pm.vmaxMeasured);
    add("PlatformModel.Delay_N", pm.delayN);
    add("PlatformModel.Tau_N", pm.tauN);
    add("PlatformModel.Res_N", pm.resN);
    add("PlatformModel.Bias_N", pm.biasN);
    add("PlatformModel.Dir_N", pm.dirN);
    add("PlatformModel.Vmax_N", pm.vmaxN);
    add("PlatformModel.Reason", QString::fromStdString(pm.reason));
    add("PlatformModel.Source", QString::fromStdString(pm.source));
    add("PlatformModel.Generated_Utc", QString::fromStdString(pm.generatedUtc));
    enqueueSave(batch, /*replaceAll=*/false);
    qInfo() << "[PLATFORM_ID] saved to" << settings_file_name
            << "Valid=true (config-only; AUTOTRACK 136 B / v2 unchanged)";
}

// ═══════════════════════════════════════════════════════════════════════════
//  Чтение рассчитанной модели (API для bridge-теста и автотюнера)
// ═══════════════════════════════════════════════════════════════════════════
PlatformModelCfg SettingsManager::readPlatformModel() const
{
    PlatformModelCfg pm = settings_store.platformModel;
    // На всякий случай освежаем provenance из плоских полей.
    syncPlatformModelFields(pm);
    return pm;
}

bool SettingsManager::loadPlatformModel(PlatformModelCfg &out) const
{
    QSettings settings(settings_file_name, QSettings::IniFormat);
    out = PlatformModelCfg{};
    out.valid = settings.value("PlatformModel.Valid", false).toBool();
    auto num = [&settings](const char *key, double fallback) {
        bool ok = false;
        const double v = settings.value(QString::fromLatin1(key), fallback).toDouble(&ok);
        return (ok && std::isfinite(v)) ? v : fallback;
    };
    auto flag = [&settings](const char *key) {
        return settings.value(QString::fromLatin1(key), false).toBool();
    };
    auto cnt = [&settings](const char *key) {
        return qBound(0, settings.value(QString::fromLatin1(key), 0).toInt(), 1000000);
    };
    out.dtMs = num("PlatformModel.Dt_Ms", 20.0);
    out.quantDeg = num("PlatformModel.Quant_Deg", 0.00067);
    out.delayMs = num("PlatformModel.Delay_Ms", 100.0);
    out.tauMs = num("PlatformModel.Tau_Ms", 60.0);
    out.resHz = num("PlatformModel.Res_Hz", 4.0);
    out.zeta = num("PlatformModel.Zeta", 0.3);
    out.biasYaw = num("PlatformModel.Bias_Yaw", 0.627131);
    out.biasPitch = num("PlatformModel.Bias_Pitch", -0.307684);
    out.crossCoupling = num("PlatformModel.Cross_Coupling", 0.0);
    out.dir = num("PlatformModel.Dir", 1.0);
    out.vmaxDegS = num("PlatformModel.Vmax_DegS", 30.0);
    out.statusPollMs = num("PlatformModel.Status_Poll_Ms", 16.0);
    out.statusReplyMs = num("PlatformModel.Status_Reply_Ms", 16.0);
    out.accelDegS2 = num("PlatformModel.Accel_DegS2", 200.0);
    out.slewDegS = num("PlatformModel.Slew_DegS", 30.0);
    out.dtMeasured = flag("PlatformModel.Dt_Measured");
    out.quantMeasured = flag("PlatformModel.Quant_Measured");
    out.delayMeasured = flag("PlatformModel.Delay_Measured");
    out.tauMeasured = flag("PlatformModel.Tau_Measured");
    out.resMeasured = flag("PlatformModel.Res_Measured");
    out.zetaMeasured = flag("PlatformModel.Zeta_Measured");
    out.biasYawMeasured = flag("PlatformModel.Bias_Yaw_Measured");
    out.biasPitchMeasured = flag("PlatformModel.Bias_Pitch_Measured");
    out.crossMeasured = flag("PlatformModel.Cross_Measured");
    out.dirMeasured = flag("PlatformModel.Dir_Measured");
    out.vmaxMeasured = flag("PlatformModel.Vmax_Measured");
    out.delayN = cnt("PlatformModel.Delay_N");
    out.tauN = cnt("PlatformModel.Tau_N");
    out.resN = cnt("PlatformModel.Res_N");
    out.biasN = cnt("PlatformModel.Bias_N");
    out.dirN = cnt("PlatformModel.Dir_N");
    out.vmaxN = cnt("PlatformModel.Vmax_N");
    out.reason = settings.value("PlatformModel.Reason", "").toString().toStdString();
    out.source = settings.value("PlatformModel.Source", "").toString().toStdString();
    out.generatedUtc = settings.value("PlatformModel.Generated_Utc", "").toString().toStdString();
    syncPlatformModelFields(out);

    // Если флаг сброшен, config.ini НЕ сертифицирован: читаем platform_model.json
    // рядом с конфигом ТОЛЬКО как диагностику. Valid остаётся false.
    if (!out.valid) {
        const QString jsonPath = QFileInfo(settings_file_name).absolutePath() +
                                 QStringLiteral("/platform_model.json");
        QFile f(jsonPath);
        if (f.open(QIODevice::ReadOnly)) {
            const auto doc = QJsonDocument::fromJson(f.readAll());
            const QJsonObject root = doc.object();
            const QJsonObject fields = root.value("fields").toObject();
            auto fromJson = [&fields, &out](ModelFieldCfg &dst, const char *name) {
                const QJsonObject o = fields.value(QString::fromLatin1(name)).toObject();
                if (o.isEmpty()) return;
                const double v = o.value("value").toDouble();
                if (std::isfinite(v)) dst.value = v;
                dst.n = o.value("n").toInt();
                dst.reason = o.value("reason").toString().toStdString();
                dst.source = o.value("source").toString().toStdString();
                const bool measured = o.value("measured").toBool();
                dst.measured = out.valid && measured;
                dst.valid = out.valid && measured;
                dst.fitted = !(out.valid && measured);
            };
            fromJson(out.dt, "dtMs");
            fromJson(out.quant, "quantDeg");
            fromJson(out.delay, "delayMs");
            fromJson(out.tau, "tauMs");
            fromJson(out.res, "resHz");
            fromJson(out.zetaF, "zeta");
            fromJson(out.biasYawF, "biasYaw");
            fromJson(out.biasPitchF, "biasPitch");
            fromJson(out.cross, "crossCoupling");
            fromJson(out.dirF, "dir");
            fromJson(out.vmax, "vmaxDegS");
        }
    }
    return out.valid;
}
