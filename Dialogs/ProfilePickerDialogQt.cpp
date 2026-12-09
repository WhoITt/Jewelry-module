#include "pch.h"
#include "ProfilePickerDialogQt.h"

#include "Profiles/ProfileTemplates.h"
#include "Profiles/ProfileValidator.h"

#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPolygonF>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <memory>

using vkr::profile::LibraryEntry;
using vkr::profile::Profile;
namespace geometry = vkr::profile::geometry;

namespace {

const QSize kPreviewSize(300, 210);
const int kArcSteps = 24;   // точек на дугу в превью

bool isTemplate(const Profile& p)
{
    return p.source.kind == "template";
}

double templateParam(const Profile& p, const char* key, double fallback)
{
    auto it = p.source.params.find(key);
    return it != p.source.params.end() ? it->second : fallback;
}

QString htmlEscape(const std::wstring& s)
{
    return QString::fromStdWString(s).toHtmlEscaped();
}

// Габарит профиля (nanoCAD, по полилинии внешнего контура): ширина и толщина.
bool profileSize(const Profile& p, double& width, double& thickness)
{
    AcGePoint2d low;
    AcGePoint2d high;
    if (!geometry::extents(p, low, high))
        return false;
    width = high.y - low.y;
    thickness = high.x - low.x;
    return true;
}

// Точки контура для рисования: точки на дугах даёт сама полилиния (getPointAtParam).
QPolygonF outline(const vkr::profile::Contour& c, const std::function<QPointF(double, double)>& map)
{
    QPolygonF poly;
    std::unique_ptr<AcDbPolyline> pl = geometry::makePolyline(c);
    const unsigned int count = pl->numVerts();
    for (unsigned int i = 0; i < count; ++i)
    {
        const int steps = pl->segType(i) == AcDbPolyline::kArc ? kArcSteps : 1;
        for (int k = 0; k < steps; ++k)
        {
            AcGePoint3d pt;
            if (pl->getPointAtParam(i + static_cast<double>(k) / steps, pt) == Acad::eOk)
                poly << map(pt.x, pt.y);
        }
    }
    return poly;
}

} // namespace

ProfilePickerDialogQt::ProfilePickerDialogQt(const std::vector<LibraryEntry>& entries, QWidget* parent,
    Purpose purpose)
    : QDialog(parent)
    , m_entries(entries)
    , m_purpose(purpose)
{
    setupUi();
    if (!m_entries.empty())
        m_list->setCurrentRow(0);
    else
        updatePreview();
}

void ProfilePickerDialogQt::setupUi()
{
    const bool forEdit = m_purpose == Purpose::OpenForEdit;
    setWindowTitle(QString::fromWCharArray(forEdit ? L"Правка профиля из библиотеки"
                                                   : L"Кольцо по профилю из библиотеки"));

    m_list = new QListWidget(this);
    m_list->setMinimumWidth(240);
    for (size_t i = 0; i < m_entries.size(); ++i)
    {
        const LibraryEntry& e = m_entries[i];
        auto* item = new QListWidgetItem(
            QString::fromStdWString(e.profile.name) + QString::fromWCharArray(L"  —  ") +
            QString::fromStdWString(e.sourceName));
        item->setData(Qt::UserRole, static_cast<int>(i));
        m_list->addItem(item);
    }

    m_preview = new QLabel(this);
    m_preview->setFixedSize(kPreviewSize);
    m_preview->setAlignment(Qt::AlignCenter);

    m_info = new QLabel(this);
    m_info->setWordWrap(true);

    m_diameter = new QDoubleSpinBox(this);
    m_diameter->setRange(10.0, 30.0);
    m_diameter->setSingleStep(0.25);
    m_diameter->setDecimals(2);
    m_diameter->setValue(17.0);
    m_diameter->setSuffix(QString::fromWCharArray(L" мм"));

    m_width = new QDoubleSpinBox(this);
    m_width->setRange(0.5, 20.0);
    m_width->setSingleStep(0.1);
    m_width->setDecimals(2);
    m_width->setSuffix(QString::fromWCharArray(L" мм"));

    m_thickness = new QDoubleSpinBox(this);
    m_thickness->setRange(0.3, 10.0);
    m_thickness->setSingleStep(0.1);
    m_thickness->setDecimals(2);
    m_thickness->setSuffix(QString::fromWCharArray(L" мм"));

    m_method = new QComboBox(this);
    m_method->addItem(QString::fromWCharArray(L"Вращение (revolve)"), "revolve");
    m_method->addItem(QString::fromWCharArray(L"Выдавливание по траектории (sweep)"), "sweep");

    m_report = new QLabel(this);
    m_report->setWordWrap(true);
    m_report->setTextFormat(Qt::RichText);

    m_sizeForm = new QWidget(this);
    auto* form = new QFormLayout(m_sizeForm);
    form->setContentsMargins(0, 0, 0, 0);
    form->addRow(QString::fromWCharArray(L"Размер кольца (внутр. диаметр):"), m_diameter);
    form->addRow(QString::fromWCharArray(L"Ширина (вдоль пальца):"), m_width);
    form->addRow(QString::fromWCharArray(L"Толщина (радиально):"), m_thickness);
    form->addRow(QString::fromWCharArray(L"Способ построения:"), m_method);
    m_sizeForm->setVisible(!forEdit);

    auto* right = new QVBoxLayout();
    right->addWidget(m_preview);
    right->addWidget(m_info);
    right->addWidget(m_sizeForm);
    right->addWidget(m_report);
    right->addStretch(1);

    auto* columns = new QHBoxLayout();
    columns->addWidget(m_list, 1);
    columns->addLayout(right, 2);

    m_buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_buttons->button(QDialogButtonBox::Ok)->setText(
        QString::fromWCharArray(forEdit ? L"Открыть в чертеже" : L"Построить"));
    m_buttons->button(QDialogButtonBox::Cancel)->setText(QString::fromWCharArray(L"Отмена"));

    auto* root = new QVBoxLayout(this);
    root->addLayout(columns);
    root->addWidget(m_buttons);

    connect(m_buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int) { onProfileChanged(); });
    connect(m_width, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { onWidthChanged(); });
    connect(m_thickness, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { updatePreview(); });
    connect(m_diameter, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { updatePreview(); });
}

const LibraryEntry* ProfilePickerDialogQt::current() const
{
    const QListWidgetItem* item = m_list->currentItem();
    if (item == nullptr)
        return nullptr;
    const int index = item->data(Qt::UserRole).toInt();
    if (index < 0 || index >= static_cast<int>(m_entries.size()))
        return nullptr;
    return &m_entries[index];
}

void ProfilePickerDialogQt::onProfileChanged()
{
    const LibraryEntry* e = current();
    if (e == nullptr)
    {
        updatePreview();
        return;
    }

    double w = 0.0;
    double t = 0.0;
    profileSize(e->profile, w, t);
    const bool tpl = isTemplate(e->profile);
    {
        QSignalBlocker blockW(m_width);
        QSignalBlocker blockT(m_thickness);

        // Пределы полей: у шаблона — его собственные, иначе в окне можно ввести
        // значение, которое шаблон молча обрежет.
        m_width->setRange(0.5, 20.0);
        m_thickness->setRange(0.3, 10.0);
        if (tpl)
        {
            if (const vkr::profile::IProfileTemplate* tp = vkr::profile::findTemplate(e->profile.source.templateId))
            {
                for (const vkr::profile::ParamDef& d : tp->parameters())
                {
                    if (d.key == vkr::profile::kParamWidth)
                        m_width->setRange(d.minValue, d.maxValue);
                    else if (d.key == vkr::profile::kParamThickness)
                        m_thickness->setRange(d.minValue, d.maxValue);
                }
            }
        }
        else if (w > 0.0)
        {
            m_width->setRange((std::max)(0.1, w * 0.1), w * 10.0);
            m_thickness->setRange(0.0, (std::max)(10.0, t * 10.0));
        }

        m_width->setValue(tpl ? templateParam(e->profile, vkr::profile::kParamWidth, w) : w);
        m_thickness->setValue(tpl ? templateParam(e->profile, vkr::profile::kParamThickness, t) : t);
    }
    m_widthEdited = false;
    // У нарисованного профиля толщина следует за шириной (равномерный масштаб).
    m_thickness->setEnabled(tpl);

    QString info = QString::fromWCharArray(L"<b>") + htmlEscape(e->profile.name) + "</b> (" +
                   htmlEscape(e->sourceName);
    if (!e->readOnly)
        info += QString::fromWCharArray(L", ред. %1").arg(e->profile.revision);
    info += ")";
    if (!e->profile.description.empty())
        info += "<br>" + htmlEscape(e->profile.description);
    if (m_purpose == Purpose::OpenForEdit)
    {
        info += QString::fromWCharArray(e->readOnly
            ? L"<br>Встроенный шаблон: после правки сохранится как ваша копия."
            : L"<br>После правки сохранится новая редакция этой же записи.");
    }
    else if (!tpl)
    {
        info += QString::fromWCharArray(L"<br>Нарисованный профиль: масштабируется по ширине равномерно.");
    }
    m_info->setText(info);

    updatePreview();
}

void ProfilePickerDialogQt::onWidthChanged()
{
    // Программные изменения идут под QSignalBlocker, сюда попадает только ввод пользователя.
    m_widthEdited = true;
    const LibraryEntry* e = current();
    double w = 0.0;
    double t = 0.0;
    if (e != nullptr && !isTemplate(e->profile) && profileSize(e->profile, w, t) && w > 0.0)
    {
        QSignalBlocker block(m_thickness);
        m_thickness->setValue(t * m_width->value() / w);
    }
    updatePreview();
}

Profile ProfilePickerDialogQt::sizedProfile() const
{
    const LibraryEntry* e = current();
    if (e == nullptr)
        return Profile();
    if (m_purpose == Purpose::OpenForEdit)
        return e->profile;   // как записан в библиотеке
    if (isTemplate(e->profile))
        return vkr::profile::sizeProfile(e->profile, m_width->value(), m_thickness->value());
    return vkr::profile::sizeProfile(e->profile, m_widthEdited ? m_width->value() : 0.0, 0.0);
}

void ProfilePickerDialogQt::updatePreview()
{
    QPushButton* ok = m_buttons != nullptr ? m_buttons->button(QDialogButtonBox::Ok) : nullptr;
    const LibraryEntry* e = current();
    if (e == nullptr)
    {
        m_preview->setPixmap(QPixmap());
        m_report->setText(QString::fromWCharArray(L"Библиотека пуста."));
        if (ok != nullptr)
            ok->setEnabled(false);
        return;
    }

    const Profile sized = sizedProfile();
    m_preview->setPixmap(renderProfile(sized, kPreviewSize));

    vkr::profile::ValidationContext ctx;
    if (m_purpose == Purpose::BuildRing)
        ctx.axisDistance = m_diameter->value() * 0.5;
    const vkr::profile::ValidationReport report = vkr::profile::validateProfile(sized, ctx);

    QString text;
    for (const vkr::profile::Issue& issue : report.issues)
    {
        const bool isError = issue.severity == vkr::profile::Severity::Error;
        text += QString("<div style='color:%1'>%2</div>")
                    .arg(isError ? "#d04040" : "#c08000")
                    .arg(htmlEscape(issue.message));
    }
    if (report.ok() && report.issues.empty())
        text = QString::fromWCharArray(L"<div style='color:#2e8b57'>Проверка пройдена.</div>");
    m_report->setText(text);

    // Профиль с ошибками можно открыть для правки — затем его и исправляют.
    if (ok != nullptr)
        ok->setEnabled(m_purpose == Purpose::OpenForEdit || report.ok());
}

QPixmap ProfilePickerDialogQt::renderProfile(const Profile& p, const QSize& size)
{
    QPixmap pixmap(size);
    pixmap.fill(QColor(48, 48, 54));
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    AcGePoint2d low;
    AcGePoint2d high;
    if (!geometry::extents(p, low, high))
        return pixmap;
    const double width = high.y - low.y;
    const double thickness = high.x - low.x;
    if (width <= 0.0 || thickness <= 0.0)
        return pixmap;

    // Экран: x — вдоль пальца (V), y — наружу (U) вверх; внутренняя сторона снизу.
    const double margin = 28.0;
    const double scale = (std::min)((size.width() - 2.0 * margin) / width,
                                    (size.height() - 2.0 * margin) / thickness);
    const double midV = (low.y + high.y) * 0.5;
    const double midU = (low.x + high.x) * 0.5;
    const std::function<QPointF(double, double)> map = [&](double u, double v) -> QPointF
    {
        return QPointF(size.width() * 0.5 + (v - midV) * scale,
                       size.height() * 0.5 - (u - midU) * scale);
    };

    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);
    for (const vkr::profile::Contour& c : p.contours)
    {
        const QPolygonF poly = outline(c, map);
        if (!poly.isEmpty())
        {
            path.addPolygon(poly);
            path.closeSubpath();
        }
    }
    painter.setPen(QPen(QColor(240, 220, 150), 1.6));
    painter.setBrush(QBrush(QColor(212, 175, 55, 210)));
    painter.drawPath(path);

    // Внутренняя поверхность кольца (U = базовая точка) и сама базовая точка.
    const QPointF anchor = map(p.anchor.x, p.anchor.y);
    painter.setPen(QPen(QColor(120, 160, 220), 1.0, Qt::DashLine));
    painter.drawLine(QPointF(6.0, anchor.y()), QPointF(size.width() - 6.0, anchor.y()));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(120, 160, 220));
    painter.drawEllipse(anchor, 3.0, 3.0);

    painter.setPen(QColor(210, 210, 215));
    const QString dims = QString::fromWCharArray(L"%1 × %2 мм")
                             .arg(width, 0, 'f', 2)
                             .arg(thickness, 0, 'f', 2);
    painter.drawText(QRectF(0, size.height() - 22.0, size.width(), 20.0), Qt::AlignCenter, dims);
    return pixmap;
}

std::string ProfilePickerDialogQt::selectedProfileId() const
{
    const LibraryEntry* e = current();
    return e != nullptr ? e->profile.id : std::string();
}

double ProfilePickerDialogQt::innerDiameter() const
{
    return m_diameter->value();
}

double ProfilePickerDialogQt::width() const
{
    return m_width->value();
}

double ProfilePickerDialogQt::thickness() const
{
    return m_thickness->value();
}

std::string ProfilePickerDialogQt::method() const
{
    return m_method->currentData().toString().toStdString();
}
