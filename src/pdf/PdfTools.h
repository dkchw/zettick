#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <memory>

struct PdfSource;

class PdfTools : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString fileName READ fileName NOTIFY changed)
    Q_PROPERTY(QUrl sourceFolder READ sourceFolder NOTIFY changed)
    Q_PROPERTY(int pages READ pages NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QStringList bookmarkLevels READ bookmarkLevels NOTIFY loaded)
    Q_PROPERTY(QUrl desktop READ desktop CONSTANT)

public:
    using QObject::QObject;
    enum Boundary { LastPage, FirstPage, Bookmark };
    Q_ENUM(Boundary)

    bool busy() const { return m_busy; }
    QString message() const { return m_message; }
    QString fileName() const;
    QUrl sourceFolder() const;
    int pages() const;
    QUrl desktop() const;
    QStringList bookmarkLevels() const;

    Q_INVOKABLE QString folderPath(const QUrl &folder) const { return folder.toLocalFile(); }
    Q_INVOKABLE QString sectionFolderPath() const;
    Q_INVOKABLE void load(const QUrl &file);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QString markdown(bool pageNumbers) const;
    Q_INVOKABLE void copyOutline(bool pageNumbers) const;
    Q_INVOKABLE QVariantMap plan(int boundary, const QString &cuts, bool individual, int maxLevel = 0) const;
    Q_INVOKABLE void exportPdf(const QUrl &folder, int boundary, const QString &cuts,
                               bool individual, const QList<int> &selection, int maxLevel = 0,
                               bool alwaysCreateFolder = false);

signals:
    void changed();
    void loaded();

private:
    std::shared_ptr<const PdfSource> m_source;
    QString m_message;
    bool m_busy = false;
};
