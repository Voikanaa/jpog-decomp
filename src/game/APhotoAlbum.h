#pragma once

// The player's photos of dinosaurs (SimJP.exe). Not written yet: only what finished code uses.
class APhotoAlbum
{
public:
	bool IsPhotoAlbumDialogEnabled();
	void AdjustPenalty(const float& amount, bool isAdded);
	void ResetAlbum(bool);
};
