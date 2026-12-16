// Copyright (c) 2026 Francesco Settembrini

#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QAction>
#include <QtWidgets/QApplication>
#include <QtGui/QClipboard>
#include <QtGui/QContextMenuEvent>
#include <QtCore/QDateTime>


#include "TFormInfo.h"


TFormInfo *g_pFormInfo = nullptr;


TFormInfo::TFormInfo(QWidget* parent, Qt::WindowFlags f) : QWidget(parent, f)
{
    m_pTextEdit = nullptr;

    InitLayout();

    connect(m_pTextEdit, &QWidget::customContextMenuRequested, this, &TFormInfo::showCustomContextMenu);
}

TFormInfo::~TFormInfo()
{
}


void TFormInfo::InitLayout()
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    // Impedisce al layout di imporre il minimumSizeHint() del QTextEdit alla finestra!
    layout->setSizeConstraint(QLayout::SetNoConstraint);

    m_pTextEdit = new QTextEdit(this);
    m_pTextEdit->setReadOnly(true);
    m_pTextEdit->setUndoRedoEnabled(false);

    // Consolas a 9pt: proporzioni originali intatte, ma molto più compatto del 10pt
    QFont monoFont("Consolas", 9);
    if (!monoFont.exactMatch()) {
        monoFont.setStyleHint(QFont::Monospace);
    }
    m_pTextEdit->setFont(monoFont);

    // Riduce solo il bordo bianco interno inutile (da 4px a 2px)
    m_pTextEdit->document()->setDocumentMargin(2);

    layout->addWidget(m_pTextEdit);

    m_pTextEdit->setContextMenuPolicy(Qt::CustomContextMenu);
}


//void TFormInfo::Print(const QString& text, QColor color)
//{
//    //kQString timestamp = QDateTime::currentDateTime().toString("[HH:mm:ss] ");
//
//    QString htmlMessage = QString("<span style=\"color:%1;\">%2</span>")
//        .arg(color.name(), text);
//
//    m_pTextEdit->append(htmlMessage);
//}
void TFormInfo::Print(const QString& text, QColor color)
{
    // Escape dei caratteri speciali HTML (<, >, &) per non rompere lo span
    QString escapedText = text.toHtmlEscaped();

    // white-space: pre-wrap preserva \n e spazi multipli senza toccare il testo!
    QString htmlMessage = QString("<span style=\"color:%1; white-space: pre-wrap;\">%2</span>")
        .arg(color.name(), escapedText);

    m_pTextEdit->append(htmlMessage);
}

void TFormInfo::Print(const std::stringstream& ss, QColor color)
{
    Print(QString::fromStdString(ss.str()), color);
}


void TFormInfo::Clear()
{
    m_pTextEdit->clear();
}

void TFormInfo::showCustomContextMenu(const QPoint& pos)
{
    QMenu contextMenu(m_pTextEdit);

    QAction* pActionCopy = contextMenu.addAction("Copy");
    contextMenu.addSeparator();
    QAction* pActionCopyAll = contextMenu.addAction("Copy All");
    pActionCopy->setEnabled(m_pTextEdit->textCursor().hasSelection());

    contextMenu.addSeparator();
    QAction* pActionClear = contextMenu.addAction("Clear All");
    QAction* pSelectedAction = contextMenu.exec(m_pTextEdit->mapToGlobal(pos));

    if (pSelectedAction == pActionCopy)
    {
        m_pTextEdit->copy();
    }
    else if (pSelectedAction == pActionCopyAll)
    {
        QClipboard* clipboard = QApplication::clipboard();
        if (clipboard) {
            clipboard->setText(m_pTextEdit->toPlainText());
        }
    }
    else if (pSelectedAction == pActionClear)
    {
        m_pTextEdit->clear();
    }
}

void TFormInfo::Print(const std::vector<std::string>& StringList, QColor color)
{
    for( auto str : StringList )
    {
        Print(QString::fromUtf8(str.c_str()), color);
    }
}

