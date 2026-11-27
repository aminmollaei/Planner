// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Planner contributors

#include "Exporter.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QPageLayout>
#include <QPrintDialog>
#include <QPrinter>
#include <QSaveFile>
#include <QTextDocument>

#include <algorithm>

namespace Exporter {

namespace {

struct Row {
    QString type;    // Day, Week, Month, Year
    QString period;  // readable, in the calendar region's language
    QString date;    // the stored key: 2026-11-27, 2026-11, 2026
    QString task;
    bool done;
    QString created; // ISO date and time, local
};

QString typeName(Scope s)
{
    switch (s) {
    case Scope::Day: return QCoreApplication::translate("Exporter", "Day");
    case Scope::Week: return QCoreApplication::translate("Exporter", "Week");
    case Scope::Month: return QCoreApplication::translate("Exporter", "Month");
    case Scope::Year: return QCoreApplication::translate("Exporter", "Year");
    }
    return {};
}

QDate keyDate(Scope s, const QString &key)
{
    switch (s) {
    case Scope::Day:
    case Scope::Week: return QDate::fromString(key, QStringLiteral("yyyy-MM-dd"));
    case Scope::Month: return QDate::fromString(key + QStringLiteral("-01"), QStringLiteral("yyyy-MM-dd"));
    case Scope::Year: return QDate::fromString(key + QStringLiteral("-01-01"), QStringLiteral("yyyy-MM-dd"));
    }
    return {};
}

QList<Row> rows(QList<Task> tasks)
{
    std::stable_sort(tasks.begin(), tasks.end(), [](const Task &a, const Task &b) {
        if (a.scope != b.scope)
            return int(a.scope) < int(b.scope);
        if (a.key != b.key)
            return a.key < b.key;
        return a.created < b.created;
    });
    QList<Row> out;
    for (const Task &t : tasks) {
        const QDate d = keyDate(t.scope, t.key);
        Row r;
        r.type = typeName(t.scope);
        r.period = d.isValid() ? TaskStore::periodLabel(t.scope, d) : t.key;
        r.date = t.key;
        r.task = t.title;
        r.done = t.done;
        r.created = t.created ? QDateTime::fromMSecsSinceEpoch(t.created).toString(QStringLiteral("yyyy-MM-dd HH:mm")) : QString();
        out.append(r);
    }
    return out;
}

QStringList headers()
{
    return {QCoreApplication::translate("Exporter", "Type"), QCoreApplication::translate("Exporter", "Period"),
            QCoreApplication::translate("Exporter", "Date"), QCoreApplication::translate("Exporter", "Task"),
            QCoreApplication::translate("Exporter", "Done"), QCoreApplication::translate("Exporter", "Created")};
}

QStringList cells(const Row &r)
{
    return {r.type, r.period, r.date, r.task,
            r.done ? QCoreApplication::translate("Exporter", "Yes") : QCoreApplication::translate("Exporter", "No"),
            r.created};
}

bool writeFile(const QString &path, const QByteArray &data, QString *error)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
        if (error)
            *error = f.errorString();
        return false;
    }
    return true;
}

// ---- CSV ------------------------------------------------------------------

QByteArray toCsv(const QList<Row> &rs)
{
    auto field = [](QString s) {
        if (s.contains(QLatin1Char(',')) || s.contains(QLatin1Char('"')) || s.contains(QLatin1Char('\n'))
            || s.contains(QLatin1Char('\r'))) {
            s.replace(QLatin1Char('"'), QStringLiteral("\"\""));
            s = QLatin1Char('"') + s + QLatin1Char('"');
        }
        return s;
    };
    QString out;
    auto line = [&](const QStringList &fs) {
        QStringList q;
        for (const QString &f : fs)
            q << field(f);
        out += q.join(QLatin1Char(',')) + QStringLiteral("\r\n");
    };
    line(headers());
    for (const Row &r : rs)
        line(cells(r));
    // The BOM makes Excel read the file as UTF-8 (Persian, Arabic, ...).
    return QByteArray("\xEF\xBB\xBF") + out.toUtf8();
}

// ---- JSON -----------------------------------------------------------------

QByteArray toJson(const QList<Row> &rs)
{
    QJsonArray arr;
    for (const Row &r : rs) {
        QJsonObject o;
        o[QStringLiteral("type")] = r.type.toLower();
        o[QStringLiteral("period")] = r.period;
        o[QStringLiteral("date")] = r.date;
        o[QStringLiteral("task")] = r.task;
        o[QStringLiteral("done")] = r.done;
        o[QStringLiteral("created")] = r.created;
        arr.append(o);
    }
    QJsonObject root;
    root[QStringLiteral("app")] = QStringLiteral("Planner");
    root[QStringLiteral("version")] = QCoreApplication::applicationVersion();
    root[QStringLiteral("exported")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root[QStringLiteral("tasks")] = arr;
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

// ---- Excel (.xlsx) --------------------------------------------------------
// An .xlsx file is a zip of a few XML files. Qt has no public zip writer, so
// this stores them uncompressed, which every spreadsheet program accepts.

quint32 crc32(const QByteArray &data)
{
    static quint32 table[256];
    static bool init = false;
    if (!init) {
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        init = true;
    }
    quint32 c = 0xFFFFFFFFu;
    for (char ch : data)
        c = table[(c ^ quint8(ch)) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

class ZipWriter {
public:
    void add(const QByteArray &name, const QByteArray &data)
    {
        const quint32 crc = crc32(data);
        const quint32 offset = quint32(m_out.size());
        // Local file header
        u32(m_out, 0x04034b50); u16(m_out, 20); u16(m_out, 0x0800); u16(m_out, 0);
        u16(m_out, 0); u16(m_out, 0x21); // time, date (1980-01-01)
        u32(m_out, crc); u32(m_out, quint32(data.size())); u32(m_out, quint32(data.size()));
        u16(m_out, quint16(name.size())); u16(m_out, 0);
        m_out += name;
        m_out += data;
        // Central directory entry
        u32(m_dir, 0x02014b50); u16(m_dir, 20); u16(m_dir, 20); u16(m_dir, 0x0800); u16(m_dir, 0);
        u16(m_dir, 0); u16(m_dir, 0x21);
        u32(m_dir, crc); u32(m_dir, quint32(data.size())); u32(m_dir, quint32(data.size()));
        u16(m_dir, quint16(name.size())); u16(m_dir, 0); u16(m_dir, 0); u16(m_dir, 0); u16(m_dir, 0);
        u32(m_dir, 0); u32(m_dir, offset);
        m_dir += name;
        ++m_count;
    }

    QByteArray finish()
    {
        QByteArray out = m_out;
        const quint32 dirOffset = quint32(out.size());
        out += m_dir;
        u32(out, 0x06054b50); u16(out, 0); u16(out, 0); u16(out, m_count); u16(out, m_count);
        u32(out, quint32(m_dir.size())); u32(out, dirOffset); u16(out, 0);
        return out;
    }

private:
    static void u16(QByteArray &b, quint16 v) { b.append(char(v & 0xFF)); b.append(char(v >> 8)); }
    static void u32(QByteArray &b, quint32 v) { u16(b, quint16(v & 0xFFFF)); u16(b, quint16(v >> 16)); }

    QByteArray m_out, m_dir;
    quint16 m_count = 0;
};

QString xmlText(const QString &s)
{
    QString out;
    out.reserve(s.size());
    for (QChar c : s) {
        const ushort u = c.unicode();
        if (u < 0x20 && u != '\t' && u != '\n' && u != '\r')
            continue; // not allowed in XML
        switch (u) {
        case '&': out += QStringLiteral("&amp;"); break;
        case '<': out += QStringLiteral("&lt;"); break;
        case '>': out += QStringLiteral("&gt;"); break;
        case '"': out += QStringLiteral("&quot;"); break;
        default: out += c;
        }
    }
    return out;
}

QString columnName(int col)
{
    QString s;
    for (++col; col > 0; col = (col - 1) / 26)
        s.prepend(QChar('A' + (col - 1) % 26));
    return s;
}

QByteArray toXlsx(const QList<Row> &rs)
{
    QString sheet = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<sheetViews><sheetView workbookViewId=\"0\"><pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/></sheetView></sheetViews>"
        "<cols><col min=\"1\" max=\"1\" width=\"9\" customWidth=\"1\"/><col min=\"2\" max=\"2\" width=\"28\" customWidth=\"1\"/>"
        "<col min=\"3\" max=\"3\" width=\"12\" customWidth=\"1\"/><col min=\"4\" max=\"4\" width=\"60\" customWidth=\"1\"/>"
        "<col min=\"5\" max=\"5\" width=\"7\" customWidth=\"1\"/><col min=\"6\" max=\"6\" width=\"17\" customWidth=\"1\"/></cols>"
        "<sheetData>");
    auto row = [&](int r, const QStringList &cs, int style) {
        sheet += QStringLiteral("<row r=\"%1\">").arg(r);
        for (int c = 0; c < cs.size(); ++c)
            sheet += QStringLiteral("<c r=\"%1%2\" t=\"inlineStr\" s=\"%3\"><is><t xml:space=\"preserve\">%4</t></is></c>")
                         .arg(columnName(c)).arg(r).arg(style).arg(xmlText(cs[c]));
        sheet += QStringLiteral("</row>");
    };
    row(1, headers(), 1);
    for (int i = 0; i < rs.size(); ++i)
        row(i + 2, cells(rs[i]), 2);
    sheet += QStringLiteral("</sheetData>");
    if (!rs.isEmpty())
        sheet += QStringLiteral("<autoFilter ref=\"A1:F%1\"/>").arg(rs.size() + 1);
    sheet += QStringLiteral("</worksheet>");

    ZipWriter zip;
    zip.add("[Content_Types].xml",
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
            "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
            "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
            "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
            "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
            "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
            "</Types>");
    zip.add("_rels/.rels",
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
            "</Relationships>");
    zip.add("xl/workbook.xml",
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
            "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
            "<sheets><sheet name=\"Tasks\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
            "<definedNames><definedName name=\"_xlnm._FilterDatabase\" localSheetId=\"0\" hidden=\"1\">Tasks!$A$1:$F$1</definedName></definedNames>"
            "</workbook>");
    zip.add("xl/_rels/workbook.xml.rels",
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
            "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
            "</Relationships>");
    // Style 0: default, 1: bold header, 2: wrapped text aligned to the top.
    zip.add("xl/styles.xml",
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
            "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
            "<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
            "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
            "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFFDE7EC\"/><bgColor indexed=\"64\"/></patternFill></fill></fills>"
            "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
            "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
            "<cellXfs count=\"3\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
            "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\"/>"
            "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf></cellXfs>"
            "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
            "</styleSheet>");
    zip.add("xl/worksheets/sheet1.xml", sheet.toUtf8());
    return zip.finish();
}

// ---- PDF and print ----------------------------------------------------------

QString toHtml(const QList<Row> &rs)
{
    QString html = QStringLiteral(
        "<html><body style=\"font-family:'Segoe UI'; font-size:10pt; color:#1f212b;\">"
        "<h2 style=\"margin:0;\">Planner</h2>"
        "<p style=\"color:#777; margin-top:2px;\">%1</p>")
        .arg(QLocale().toString(QDateTime::currentDateTime(), QLocale::LongFormat).toHtmlEscaped());
    if (rs.isEmpty())
        return html + QStringLiteral("<p>%1</p></body></html>").arg(QCoreApplication::translate("Exporter", "No tasks."));

    QString currentType;
    QString currentPeriod;
    for (const Row &r : rs) {
        if (r.type != currentType) {
            if (!currentType.isEmpty())
                html += QStringLiteral("</table>");
            currentType = r.type;
            currentPeriod.clear();
            html += QStringLiteral("<h3 style=\"color:#d4587a; margin-top:14px; margin-bottom:4px;\">%1</h3>"
                                   "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"4\" style=\"border-collapse:collapse;\">")
                        .arg(r.type.toHtmlEscaped());
        }
        const bool newPeriod = r.period != currentPeriod;
        currentPeriod = r.period;
        const QString dir = r.task.isRightToLeft() ? QStringLiteral("rtl") : QStringLiteral("ltr");
        html += QStringLiteral("<tr>"
                               "<td width=\"30%\" style=\"border-top:1px solid %1; color:#555;\">%2</td>"
                               "<td width=\"5%\" style=\"border-top:1px solid #eee;\">%3</td>"
                               "<td style=\"border-top:1px solid #eee;%4\" dir=\"%5\">%6</td></tr>")
                    .arg(newPeriod ? QStringLiteral("#ccc") : QStringLiteral("#fff"),
                         newPeriod ? r.period.toHtmlEscaped() : QString(),
                         r.done ? QStringLiteral("&#10003;") : QStringLiteral("&#9675;"),
                         r.done ? QStringLiteral(" color:#888; text-decoration:line-through;") : QString(),
                         dir, r.task.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")));
    }
    return html + QStringLiteral("</table></body></html>");
}

void render(const QList<Row> &rs, QPrinter *printer)
{
    QTextDocument doc;
    doc.setHtml(toHtml(rs));
    doc.print(printer);
}

} // namespace

QString fileSuffix(Format format)
{
    switch (format) {
    case Format::Excel: return QStringLiteral("xlsx");
    case Format::Csv: return QStringLiteral("csv");
    case Format::Json: return QStringLiteral("json");
    case Format::Pdf: return QStringLiteral("pdf");
    }
    return {};
}

bool exportTo(Format format, const QString &path, QList<Task> tasks, QString *error)
{
    const QList<Row> rs = rows(std::move(tasks));
    switch (format) {
    case Format::Excel: return writeFile(path, toXlsx(rs), error);
    case Format::Csv: return writeFile(path, toCsv(rs), error);
    case Format::Json: return writeFile(path, toJson(rs), error);
    case Format::Pdf: {
        QPrinter printer(QPrinter::HighResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(path);
        printer.setPageSize(QPageSize(QPageSize::A4));
        printer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
        printer.setDocName(QStringLiteral("Planner"));
        QFile::remove(path); // so a failed write isn't hidden by an old file
        render(rs, &printer);
        if (!QFileInfo::exists(path)) {
            if (error)
                *error = QCoreApplication::translate("Exporter", "The PDF could not be written.");
            return false;
        }
        return true;
    }
    }
    return false;
}

void print(QList<Task> tasks, QWidget *parent)
{
    QPrinter printer(QPrinter::HighResolution);
    printer.setDocName(QStringLiteral("Planner"));
    QPrintDialog dialog(&printer, parent);
    dialog.setWindowTitle(QCoreApplication::translate("Exporter", "Print tasks"));
    if (dialog.exec() == QDialog::Accepted)
        render(rows(std::move(tasks)), &printer);
}

} // namespace Exporter
