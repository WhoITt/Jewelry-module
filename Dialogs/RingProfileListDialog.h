#pragma once
#include <QDialog>
#include <Ring/CRingEntity.h>

class QVBoxLayout;

class RingProfileListDialog : public QDialog
{
public:
	//Q_OBJECT
public:
	explicit RingProfileListDialog( QWidget* parent = nullptr);
	~RingProfileListDialog();
	//void setProfileList(const std::vector<RingProfileData>&);
	//const std::vector<RingProfileData>& getUpdatedProfList() const;
	void setRing(CRingEntity& ring);
	int getChosenProfIndex();

private:
	//std::vector<RingProfileData> m_profiles;
	void rebuildList();
	QVBoxLayout* m_listLayout = nullptr;
	QPushButton* btnEdit = nullptr;
	int m_selectedIndex = -1;
	CRingEntity* ent=nullptr;
};

