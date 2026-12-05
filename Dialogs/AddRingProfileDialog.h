#pragma once
#include <QDialog>
#include <qdialog.h>
#include "dbmain.h"
#include "dbents.h"
#include "dbid.h"
#include "gepnt3d.h"
#include "gept2dar.h"
#include "gevec3d.h"
#include "gemat3d.h"
#include <qlayout.h>

class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QSlider;
class QColor;
class RingProfileLibrary;

class AddRingProfileDialog : public QDialog
{
public:
	enum RingProfileType
	{
		kProfileHalfRound = 0,
		kProfileFlat = 1,
		kProfileComfort = 2,
		kProfileConcave = 3,
		kProfileNone=4
	};
	explicit  AddRingProfileDialog(QWidget* parent = nullptr);
	~AddRingProfileDialog() override = default;
	bool setRingProfileLibruary(RingProfileLibrary& lib);
	int selectedProfileType();// геттер для типа
	double getAngleOnCircle();//геттер угла
	enum { kCreateRing=3,
		kResultSelectRing = 2 };          
	void SetRingId(const AcDbObjectId& id) { selectedRingId = id; }
	AcDbSoftPointerId GetRingId();
	bool setRingId(const AcDbObjectId& id);
	void setExistingAngles(const std::vector<double>& angles) { m_existingAngles = angles; }
private:
	QLabel* m_labelAngleValue = nullptr;
	QHBoxLayout* angleRow = nullptr;
	std::vector<double> m_existingAngles;
	void onCreateRingClicked();
	void onExtraButton2Clicked();
	void onAngleChanged(double value);
	AcDbSoftPointerId selectedRingId = nullptr;
	QVector<QPushButton*> m_cards;
	RingProfileLibrary* dlglib;
	int m_selectedType = -1;
	QSlider* m_slider = nullptr;
	
	double angle = 0.0;
	QVector<QLabel*> m_previewLabels;
	void setupUi();
	QPushButton* createProfilePreview(const QString& profileName,int type);

private slots:
	void onCardClicked(int profileType);
};

