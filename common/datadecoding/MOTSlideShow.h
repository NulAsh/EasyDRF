/******************************************************************************\
 * Technische Universitaet Darmstadt, Institut fuer Nachrichtentechnik
 * Copyright (c) 2001
 *
 * Author(s):
 *	Volker Fischer
 *  Francesco Lanza
 *
 * Description:
 *	See DABMOT.cpp
 *
 ******************************************************************************
 *
 * This program is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation; either version 2 of the License, or (at your option) any later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program; if not, write to the Free Software Foundation, Inc.,
 * 59 Temple Place, Suite 330, Boston, MA 02111-1307 USA
 *
\******************************************************************************/

#if !defined(MOTSLIDESHOW_H__3B0UBVE98732KJVEW363LIHGEW982__INCLUDED_)
#define MOTSLIDESHOW_H__3B0UBVE98732KJVEW363LIHGEW982__INCLUDED_

#include "../GlobalDefinitions.h"
#include "../Vector.h"
#include "../CRC.h"
#include "DABMOT.h"



/* Classes ********************************************************************/
/* Encoder ------------------------------------------------------------------ */
class CMOTSlideShowEncoder
{
public:
	CMOTSlideShowEncoder() : vecMOTPicture(0), vecMOTSegments(0) { Init(116, false); } //
	virtual ~CMOTSlideShowEncoder() {}

	void Init(int iSegSize, bool isWaveFile);

	void GetDataUnit(CVector<_BINARY>& vecbiNewData);

	void AddFileName(const string& strFileName, 
					 const string& strFileNamenoDir,
					 CVector<short>  vecsToSend);
	void AddFileData(const string& path, const string& name, const _BYTE* data, size_t size, const CVector<short>& segments);
	void SetProtection(int level, int offset) { MOTDAB.SetProtection(level, offset); }
	void ClearAllFileNames() {vecMOTPicture.Init(0); vecMOTSegments.Init(0); }

	int GetNoOfPic(void) { return vecMOTPicture.Size(); };
	int GetPicCnt(void) { return MOTDAB.GetPicCount(); };
	int GetPicPerc(void);
	int GetPicSegmAct(void) { return MOTDAB.GetPicSegmAct(); };
	int GetPicSegmTot(void) { return MOTDAB.GetPicSegmTot(); };

protected:
	CMOTDABEnc			MOTDAB;

	CVector<CMOTObject>	vecMOTPicture;
	CVector<CVector<short> >  vecMOTSegments;
	int					iPictureCnt;
	bool startObject;
	bool waveFile;
};


/* Decoder ------------------------------------------------------------------ */
#ifndef EASYDRF_FILE_ENCODER
class CMOTSlideShowDecoder
{
public:
	CMOTSlideShowDecoder() : bNewPicture(FALSE) {}
	virtual ~CMOTSlideShowDecoder() {}

	void AddDataUnit(CVector<_BINARY>& vecbiNewData);
	_BOOLEAN GetPicture(CMOTObject& NewPic);
	_BOOLEAN GetPartPicture(CMOTObject& NewPic);
	_BOOLEAN GetActSegments(CVector<_BINARY>& NewSeg);
	_BOOLEAN GetPartBSR(int * iNumSeg, string * bsrname, char * path);

	unsigned int GetTotSize(void) { return MOTDAB.GetObjectTotSize(); }; //Original code - this fails after the first file.. Why? DM It's related to the way the incoming raw data array is sized...
	unsigned int GetActSize(void) { return MOTDAB.GetObjectActSize(); };
	unsigned int GetActPos(void)  { return MOTDAB.GetObjectActPos(); };


protected:
	_BOOLEAN	bNewPicture;
	CMOTObject	MOTPicture;
	CMOTDABDec	MOTDAB;
};



#endif
#endif // !defined(MOTSLIDESHOW_H__3B0UBVE98732KJVEW363LIHGEW982__INCLUDED_)
