#pragma once

#include "game/AGameDialog.h"

class APhotoAlbum;

// Shows the player's photos (SimJP.exe). Not written yet: only what finished code uses.
class APhotoAlbumDialog : public AGameDialog
{
public:
	static Toshi::TClass m_sClass;

	void AttachPhotoAlbum(APhotoAlbum* album);
};
