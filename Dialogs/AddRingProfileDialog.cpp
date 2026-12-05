#include "pch.h"
#include "AddRingProfileDialog.h"
#include "../ProfileLibruary/RingProfileLibrary.h"
#include <algorithm>
#include <cmath>

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSlider>
#include <QVBoxLayout>
#include "ProfilePreviewWidget.h"
#include "../Ring/CRingEntity.h"
#pragma execution_character_set("utf-8")

static const double kPreviewBandWidth = 4.0;
static const double kPreviewThickness = 2.0;

AddRingProfileDialog::AddRingProfileDialog(QWidget* parent) : QDialog(parent)
{
    setModal(true);
    resize(460, 420);
}

bool AddRingProfileDialog::setRingProfileLibruary(RingProfileLibrary& lib)
{
    dlglib = &lib;
    setupUi();          // строим окно, когда библиотека уже известна
    return true;
}

int AddRingProfileDialog::selectedProfileType()
{
    return m_selectedType;
}
double AddRingProfileDialog::getAngleOnCircle()
{
    return angle;
}

static bool isRing(const AcDbObjectId& id)
{
    if (id.isNull()) return false;
    CRingEntity* p = nullptr;
    if (acdbOpenObject(p, id, NcDb::kForRead) != Acad::eOk)
        return false;              
    p->close();
    return true;
}

bool AddRingProfileDialog::setRingId(const AcDbObjectId& id)
{
    if (id.isNull())                  // пустой id = «создать новое кольцо»
    {
        selectedRingId = AcDbObjectId();
        return true;
    }
    if (!isRing(id))
        return false;                 // прежнее значение не трогаем
    selectedRingId = id;
    return true;
}

AcDbSoftPointerId AddRingProfileDialog::GetRingId()
{
    return selectedRingId;
}

void AddRingProfileDialog::onAngleChanged(double value)
{
    angle = value;
    if (m_labelAngleValue) {
        m_labelAngleValue->setText(QString::number(value) + QString::fromWCharArray(L"°"));
    }
}

void AddRingProfileDialog::onExtraButton2Clicked()
{
    hide();                            

    ads_name ename; ads_point pt;
    if (acedEntSel(ACRX_T("\nВыберите кольцо: "), ename, pt) == RTNORM) {
        AcDbObjectId id;
        if (acdbGetObjectId(id, ename) == Acad::eOk)
            setRingId(id);
        else
            acutPrintf(L"\nВыбранный объект не является кольцом.");
    }
    //show();
    done(kResultSelectRing);
}

void AddRingProfileDialog::onCreateRingClicked()
{
    done(kCreateRing);
}

void AddRingProfileDialog::setupUi()
{
    if (!dlglib) return;
    m_cards.clear();
    QVBoxLayout* mainLayout = new QVBoxLayout(this);//создаем макет, кторый расставляет элементы
    mainLayout->setSpacing(10);//промежутки межуд виджетами
    mainLayout->setContentsMargins(16, 16, 16, 16);//отступы контента от краев контейнера

    QScrollArea* scrollArea = new QScrollArea(this);//создание прокручиваемой коробки
    scrollArea->setWidgetResizable(true);//содержимое растягивается под ширину коробки
    scrollArea->setFrameShape(QFrame::NoFrame);//без рамки

    QWidget* contentWidget = new QWidget();//коробка - контейнер
    QGridLayout* gridLayout = new QGridLayout(contentWidget);//привязываем планировщика к коробке
    gridLayout->setSpacing(15);//расст межу ячейками
    gridLayout->setContentsMargins(0, 0, 0, 0);//отступы от краев коробки

    std::vector<RingProfile> profiles = dlglib->ReturnProfileList();

    for (int i = 0; i < profiles.size(); ++i) {
        QPushButton* card = createProfilePreview(profiles[i].name,profiles[i].type);

        int row = i / 2;
        int col = i % 2;
        gridLayout->addWidget(card, row, col);
    }
    scrollArea->setWidget(contentWidget);
    mainLayout->addWidget(scrollArea, 1);

     angleRow = new QHBoxLayout();
     QLabel* angleValue = new QLabel(QString::number(angle) + QString::fromWCharArray(L"°"), this);
    m_labelAngleValue = angleValue;
    m_slider = new QSlider(Qt::Horizontal, this);
    m_slider->setRange(0, 360);
    m_slider->setValue(angle);
    angleRow->addWidget(new QLabel(trUtf8("Положение профиля"), this));
    angleRow->addWidget(m_slider, 1);
    angleRow->addWidget(angleValue);
    mainLayout->addLayout(angleRow);

    connect(m_slider, &QSlider::valueChanged, this, &AddRingProfileDialog::onAngleChanged);
    connect(m_slider, &QSlider::valueChanged, this, [angleValue](int v) { angleValue->setNum(v); });

    QDialogButtonBox* buttonBox = new QDialogButtonBox(QDialogButtonBox::Cancel);
    QPushButton* btn2 = buttonBox->addButton(trUtf8("Выбрать кольцо"), QDialogButtonBox::ActionRole);
    QPushButton* btncreate = buttonBox->addButton(tr("Создать кольцо"), QDialogButtonBox::ActionRole);
    connect(btn2, &QPushButton::clicked, this, &AddRingProfileDialog::onExtraButton2Clicked);
    connect(btncreate, &QPushButton::clicked, this, &AddRingProfileDialog::onCreateRingClicked);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    mainLayout->addWidget(buttonBox);
}

void AddRingProfileDialog::onCardClicked(int profileType)
{
    m_selectedType = profileType; 

    for (QPushButton* card : m_cards) {
        int cardType = card->property("profileType").toInt();

        if (cardType == profileType) {
            card->setStyleSheet("QPushButton { border: 2px solid #00d5d6; border-radius: 8px;color:white; background-color: #3a3a3a; }");
        }
        else {
            card->setStyleSheet("QPushButton { border: 1px solid #5b5b66; border-radius: 8px; color: black; background-color: transparent; }");
        }
    }
}

QPushButton* AddRingProfileDialog::createProfilePreview(const QString& profileName, int type)
{
    QPushButton* card = new QPushButton(this);
    card->setProperty("profileType", type);
    QVBoxLayout* cardLayout = new QVBoxLayout(card);
    cardLayout->setSpacing(5);
    cardLayout->setContentsMargins(10, 10, 10, 10);

    QPolygonF poly;
    if (dlglib)
    {
        AcGePoint3dArray pts;
        dlglib->ReturnProfileGeometry(type, kPreviewBandWidth, kPreviewThickness, pts);
        for (int i = 0; i < pts.length(); ++i)
            poly << QPointF(pts[i].x, pts[i].y);
    }
    ProfilePreviewWidget* preview = new ProfilePreviewWidget(poly, card);
    preview->setMinimumSize(170, 100);

    QLabel* nameLabel = new QLabel(profileName, card);
    nameLabel->setAlignment(Qt::AlignCenter);
    nameLabel->setStyleSheet("font-weight: bold; color: white; background: transparent;");

    cardLayout->addWidget(preview, 1);
    cardLayout->addWidget(nameLabel, 0);

    card->setMinimumSize(180, 140);  
    connect(card, &QPushButton::clicked, this, [this, type]() {
        onCardClicked(type);
        });
    m_cards.push_back(card);
    card->setStyleSheet("QPushButton { border: 1px solid #5b5b66; color: black; border-radius: 8px; background-color: transparent; }");
    return card;
}