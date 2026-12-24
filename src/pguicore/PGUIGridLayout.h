#pragma once

#include "pguicore/PGUILayoutManager.h"

// Places widgets in a table, row by row (PGUICore.dll).
class PGUIGridLayout : public Toshi::PGUILayoutManager
{
	PGUI_DECLARE_CLASS(TGUILayoutInfo, ms_layout_info)

public:
	static constexpr int MAX_ROWS = 64; // our names
	static constexpr int MAX_COLUMNS = 16;

	PGUIGridLayout();
	~PGUIGridLayout() override;

	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	PGUIGridLayout* Clone() const override;
	void DoPack(Toshi::TGUIWidget* widget) const override;
	void DoLayout(Toshi::TGUIWidget* widget, int& width, int& height) const override;

	int GetNumCOls() const; // sic
	int GetNumRows() const;
	void SetNumCols(int columns);
	void SetNumRows(int rows);

	PGUI_DECLARE_PROPERTY(columns)
	PGUI_DECLARE_PROPERTY(rows)

protected:
	PGUIGridLayout(const PGUIGridLayout& other);

private:
	std::int16_t m_iRows = 1;
	std::int16_t m_iColumns = 1;
};

JPOG_ASSERT_SIZE(PGUIGridLayout, 0x18);
