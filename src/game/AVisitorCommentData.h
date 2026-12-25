#pragma once

// What a visitor says about something, for the guestbook (SimJP.exe).
struct AVisitorCommentData
{
	AVisitorCommentData& operator=(const AVisitorCommentData& other);

	int m_iText; // our names: the first one
	int m_iNumTexts;
};
