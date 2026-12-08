// Дублирует вывод программы в файл logs/ с отметками времени.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QString>
#include <QStringList>
#include <QTextStream>
#include <QTime>
#include <cstdio>

class LogTee : public QIODevice

{
public:
    bool start(const QString &directory, const QStringList &args, QString *error)

    {
        if (!QDir().mkpath(directory)) {
            *error = "cannot create directory " + directory;
            return false;
        }

        const QString name = QDateTime::currentDateTime().toString("yyyy-MM-dd_HHmmss");
        m_path = QDir(directory).filePath("ldc_" + name + ".log");
        m_file.setFileName(m_path);

        if (!m_file.open(QIODevice::WriteOnly)) {
            *error = "cannot open " + m_path + ": " + m_file.errorString();
            return false;
        }

        if (!open(QIODevice::WriteOnly)) {
            *error = "cannot open output device";
            return false;
        }

        const QString header = "# ldc_cli session log, started "
                               + QDateTime::currentDateTime().toString(Qt::ISODate)
                               + ", arguments: " + args.join(' ') + "\n";
        m_file.write(header.toUtf8());
        m_file.flush();
        return true;
    }

    QString path() const { return m_path; }

    void logOnly(const QString &text)

    {
        QByteArray bytes;
        if (!m_lineStart)
            bytes.append('\n');
        bytes.append(stamp().toUtf8());
        bytes.append("[input] ");
        bytes.append(text.toUtf8());
        bytes.append('\n');
        m_lineStart = true;
        m_file.write(bytes);
        m_file.flush();
    }

protected:
    qint64 writeData(const char *data, qint64 len) override
    {
        std::fwrite(data, 1, static_cast<size_t>(len), stdout);
        std::fflush(stdout);

        QByteArray chunk;
        for (qint64 i = 0; i < len; ++i) {
            const char c = data[i];
            if (c == '\r')
                continue;

            if (m_lineStart) {
                chunk.append(stamp().toUtf8());
                m_lineStart = false;
            }
            chunk.append(c);
            if (c == '\n')
                m_lineStart = true;
        }
        m_file.write(chunk);
        m_file.flush();

        return len;
    }

    qint64 readData(char *, qint64) override { return -1; }

private:
    static QString stamp() { return QTime::currentTime().toString("HH:mm:ss.zzz") + " "; }

    QFile m_file;
    QString m_path;
    bool m_lineStart = true;
};

inline void logInput(QTextStream &out, const QString &text)

{
    if (auto *tee = dynamic_cast<LogTee *>(out.device()))
        tee->logOnly(text);
}
