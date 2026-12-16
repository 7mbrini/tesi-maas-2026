// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QtWidgets/QWidget>
#include <QtGui/QColor>

#include <sstream>
#include <vector>


class QTextEdit;
class TFormInfo;

extern TFormInfo *g_pFormInfo;

#ifdef _DEBUG_
#define PRINT(...) do { if (g_pFormInfo != nullptr) { g_pFormInfo->Print(__VA_ARGS__); } } while(0)
#else
//#define CLEAR()    ((void)0)
#define PRINT(...) ((void)0)
#endif

#define LOG(...) do { if (g_pFormInfo != nullptr) { g_pFormInfo->Print(__VA_ARGS__); } } while(0)
#define CLEAR()    do { if (g_pFormInfo != nullptr) { g_pFormInfo->Clear(); } } while(0)


class TFormInfo : public QWidget
{
    Q_OBJECT

public:
    explicit TFormInfo(QWidget* parent = nullptr, Qt::WindowFlags f = Qt::WindowFlags());
    virtual ~TFormInfo();

    void Clear();
    void Print(const QString& text, QColor color = Qt::black);
    void Print(const std::stringstream& ss, QColor color = Qt::black);
    void Print(const std::vector<std::string>& StringList, QColor color= Qt::black);

private slots:
    void showCustomContextMenu(const QPoint& pos);

private:
    QTextEdit* m_pTextEdit;

    void InitLayout();
};

