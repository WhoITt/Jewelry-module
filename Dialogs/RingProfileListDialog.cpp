#include "pch.h"
#include "RingProfileListDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QScrollArea>
#include <QDialogButtonBox>
#include <QMessageBox>
#include "EditSingleProfileDialog.h"

#pragma execution_character_set("utf-8")


RingProfileListDialog::RingProfileListDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QString::fromWCharArray(L"Список профилей кольца"));
    resize(500, 400);
    QVBoxLayout* mainLayout = new QVBoxLayout(this);

    QScrollArea* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    QWidget* scrollContent = new QWidget();
    m_listLayout = new QVBoxLayout(scrollContent);
    m_listLayout->setAlignment(Qt::AlignTop); 
    scrollArea->setWidget(scrollContent);

    mainLayout->addWidget(scrollArea, 1);

    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

RingProfileListDialog::~RingProfileListDialog()
{

}

void RingProfileListDialog::setRing(CRingEntity& ring)
{
    ent = &ring;
    rebuildList();
}

int RingProfileListDialog::getChosenProfIndex()
{
    return m_selectedIndex;
}

void RingProfileListDialog::rebuildList()
{
    if (!ent) return;

    QLayoutItem* item;
    while ((item = m_listLayout->takeAt(0)) != nullptr) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    for (size_t i = 0; i < ent->ProfOfRing.size(); ++i) {
        QWidget* rowWidget = new QWidget(this);
        QHBoxLayout* rowLayout = new QHBoxLayout(rowWidget);
        rowLayout->setContentsMargins(5, 5, 5, 5);

        QString info = QString("Профиль %1 | Угол: %2° | Ширина шинки: %3 | Высота профиля: %4")
            .arg(ent->ProfOfRing[i].type)
            .arg(ent->ProfOfRing[i].angle)
            .arg(ent->ProfOfRing[i].widthScale)
            .arg(ent->ProfOfRing[i].thickScale);

        QLabel* label = new QLabel(info, rowWidget);
        rowLayout->addWidget(label, 1); 

        btnEdit = new QPushButton(QString::fromWCharArray(L"Ред."), rowWidget);
        connect(btnEdit, &QPushButton::clicked, this, [this, i]() 
            {
                m_selectedIndex = i; 
                accept();
            });
        rowLayout->addWidget(btnEdit);

        QPushButton* btnDelete = new QPushButton(QString::fromWCharArray(L"Удалить"), rowWidget);
        connect(btnDelete, &QPushButton::clicked, this, [this, i]() {
            if (ent->ProfOfRing.size() <= 1) {
                QMessageBox::warning(this, "Error", "Нельзя удалить последний профиль!");
                return;
            }

            if (m_selectedIndex == i) {
                m_selectedIndex = -1;
            }
            else if (m_selectedIndex > i) {
                m_selectedIndex--;
            }

            ent->ProfOfRing.erase(ent->ProfOfRing.begin() + i);
            ent->recordGraphicsModified();
            rebuildList();
            });
        rowLayout->addWidget(btnDelete);
        m_listLayout->addWidget(rowWidget);
    }
}