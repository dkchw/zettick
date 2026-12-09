#pragma once

#include "markdown/MarkdownDocument.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <optional>

class Note : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(QString preview READ preview NOTIFY changed)
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(int completed READ completed NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool hasRecoveryDraft READ hasRecoveryDraft NOTIFY statusChanged)
    Q_PROPERTY(bool readOnly READ readOnly NOTIFY statusChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY statusChanged)
    Q_PROPERTY(bool conflict READ conflict NOTIFY statusChanged)

public:
    Note(const QString &path, const QString &draftPath, int saveDelay);
    QString source() const { return QString::fromUtf8(m_source); }
    QString preview() const { return m_document.html; }
    int total() const { return m_document.markers.size(); }
    int completed() const { return m_document.completed; }
    QString status() const { return m_status; }
    bool hasRecoveryDraft() const;
    bool readOnly() const { return m_readOnly || m_draftBlocked; }
    bool dirty() const { return m_source != m_saved || m_conflict; }
    bool conflict() const { return m_conflict; }

    Q_INVOKABLE void copySource() const;
    Q_INVOKABLE void edit(const QString &text);
    Q_INVOKABLE void copySelection(const QString &selection) const;
    Q_INVOKABLE void copyUnfinished() const;
    Q_INVOKABLE QVariantList taskTargets(QObject *quickDocument, qreal gutter) const;
    Q_INVOKABLE void syncEditor(QObject *quickDocument, const QString &text) const;
    Q_INVOKABLE bool activateTask(const QString &link);
    Q_INVOKABLE bool flush();
    Q_INVOKABLE void recoverCopy();
    Q_INVOKABLE QString diskSource() const;

signals:
    void changed();
    void statusChanged();

private:
    void updateDocument();
    void updateStatus(const QString &status);
    void refreshDisk();
    void watchFile();
    bool writeDraft() const;
    std::optional<QByteArray> readDraft() const;
    void removeDraft();

    QString m_path;
    QString m_draftPath;
    QByteArray m_source;
    QByteArray m_saved;
    MarkdownDocument m_document{QByteArray()};
    QFileSystemWatcher m_watcher;
    QTimer m_saveTimer;
    QString m_status;
    quint64 m_revision = 0;
    bool m_readOnly = false;
    bool m_draftBlocked = false;
    bool m_conflict = false;
    bool m_diskExisted = false;
};
