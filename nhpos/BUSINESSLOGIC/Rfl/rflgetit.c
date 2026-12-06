/*
****************************************************************************
**                                                                        **
**        *=*=*=*=*=*=*=*=*                                               **
**        *  NCR 2170     *             AT&T GIS Corporation, E&M OISO    **
**     @  *=*=*=*=*=*=*=*=*  0             (C) Copyright, 1995            **
**    <|\/~               ~\/|>                                           **
**   _/^\_                 _/^\_                                          **
**                                                                        **
****************************************************************************
*===========================================================================
* Title       : Decompress storage data and get 1 item
* Category    : Reentrant Finctions Library, NCR 2170 US Hospitality
* Program Name: RflGetIt.c
* --------------------------------------------------------------------------
* Abstract:
*
* --------------------------------------------------------------------------
* Update Histories                                                         
*  Date     : Ver.Rev. :   Name     : Description
* Jun-18-92 : 00.00.01 : K.Nakajima :                                    
* Jun-30-93 : 01.00.12 : K.You      : mod. RflGetStorageItem for US enhance.                                  
* May-20-94 : 02.05.00 : K.You      : bug fixed S-23 (mod. RflGetStorageItem)
* May-25-94 : 02.05.00 : K.You      : stop to fixed S-23
* Apr-04-95 : 03.00.00 : T.Nakahata : Add Coupon Feature
* Apr-14-95 : 03.00.00 : T.Nakahata : bug fixed (CHAR* -> UCHAR*)
* Apr-01-96 : 03.01.02 : M.Ozawa    : bug fixed (add print priority of condiment)
* Apr-26-96 : 03.01.04 : M.Ozawa    : bug fixed (not plu search if plu no is directed)
* 
*** NCR2171 **
* Aug-30-99 : 01.00.00 : M.Teraki   : initial (for Win32)
* Jan-28-15 : 02.02.01 : R.Chambers : new functions, source cleanup, use Major Class for RflUnZip() buff size.
* Sep-25-17 : 02.02.02 : R.Chambers : use CONST in function interfaces, modify table ItemSizeTable, updated comments.
* Sep-25-17 : 02.02.02 : R.Chambers : added new function RflGetItemStorageClassLen() for use later.
*===========================================================================
*===========================================================================
* PVCS Entry
* --------------------------------------------------------------------------
* $Revision$
* $Date$
* $Author$
* $Log$
*===========================================================================
*/

/**
;========================================================================
;+                  I N C L U D E     F I L E s                         +
;========================================================================
**/
/** -- M S -  C -- **/
#include  <tchar.h>
#include  <string.h>
#include  <stdio.h>

/** ---- 2170 local ---- **/
#include <ecr.h>
#include <pif.h>
#include <regstrct.h>
#include <transact.h>
#include <trans.h> 
#include <csop.h>
#include <rfl.h>
#include <csstbopr.h>
#include "paraequ.h"
#include "para.h"
#include "csstbpar.h"
#include "rflin.h"

/**
;========================================================================
;+                      S T A T I C    R A M s
;========================================================================
**/
/* CONST UCHAR FARCONST  aszRflPLUNo[] = "PLU%04d";  / trans.mnem and amount */

/**
;========================================================================
;+        P R O G R A M    D E C L A R A T I O N s
;========================================================================
**/

/*
*===========================================================================
** Format  : int  RflIsSpecialPlu((TCHAR *auchPLUNo, TCHAR *auchMldSpecialPlu);
*
*   Output : 
*    Input : TCHAR    auchPLUNo          - 14 digit PLU number
*            TCHAR    auchMldSpecialPlu  - 14 digit PLU number
*    InOut : none
** Return  : int       commparison result against auchMldSpecialPlu
*                      < 0 - auchPLUNo less than auchMldSpecialPlu
*                      = 0 - auchPLUNo equals auchMldSpecialPlu
*                      > 0 - auchPLUNo greater than auchMldSpecialPlu
*
** Synopsis: There are a fair number of cases in which a 14 digit PLU number auchPLUNo[]
*            is compared against a dummmy value of all binary zeros to determine if a PLU
*            number actually exists or not. This function is being provided in order to
*            replace all those instances of source like the following with a simple call
*            to this function instead.
*                   TCHAR    auchDummy[NUM_PLU_LEN] = {0};   // dummy PLU for comparison
*                   
*                   for (i = 0; i < usMaxChild; i++) {
*                       // check condiment PLU exist or not
*                       if (_tcsncmp(pItem->Condiment[i].auchPLUNo, auchDummy, NUM_PLU_LEN) == 0) {
*                           continue;
*                       }
*
*           will change to the following:
*                   for (i = 0; i < usMaxChild; i++) {
*                       // check condiment PLU exist or not
*                       if (RflIsSpecialPlu(pItem->Condiment[i].auchPLUNo, MLD_NO_DISP_PLU_DUMMY) == 0) {
*                           continue;
*                       }
*           See also comments for special PLU values of:
*             - MLD_NO_DISP_PLU_LOW
*             - MLD_NO_DISP_PLU_HIGH
*             - MLD_NO_DISP_PLU_DUMMY
*             - MLD_NONSALESITEM_PLU
*===========================================================================
*/
int RflIsSpecialPlu (CONST TCHAR *auchPLUNo, CONST TCHAR *auchMldSpecialPlu)
{
	if (! auchMldSpecialPlu)
		auchMldSpecialPlu = MLD_NO_DISP_PLU_DUMMY;

	return _tcsncmp(auchPLUNo, auchMldSpecialPlu, NUM_PLU_LEN);
}

/*
*===========================================================================
** Format  : int  RflChkSpecialPluRange (TCHAR *auchPLUNo, TCHAR *auchMldSpecialPluLow, TCHAR *auchMldSpecialPluHigh);
*
*   Output : 
*    Input : TCHAR    auchPLUNo              - 14 digit PLU number
*            TCHAR    auchMldSpecialPluLow   - 14 digit PLU number
*            TCHAR    auchMldSpecialPluHigh  - 14 digit PLU number
*    InOut : none
** Return  : int       commparison result against auchMldSpecialPluLow and auchMldSpecialPluHigh
*                      = 0 - auchPLUNo is not in the range specified
*                      = 1 - auchPLUNo is in the range specified
*
** Synopsis: There are a fair number of cases in which a 14 digit PLU number auchPLUNo[]
*            is compared against a range of special PLU numbers to determine if the PLU number
*            should be treated in a manner other than a standard PLU number. This function is being
*            provided in order to replace all those instances of source like the following with a simple call
*            to this function instead.*                   
*                   for (i = 0; i < usMaxChild; i++) {
*                       // check condiment PLU exist or not
*                       if (_tcsncmp(pItem->Condiment[i].auchPLUNo, MLD_NO_DISP_PLU_LOW, NUM_PLU_LEN) >= 0 &&
*                           _tcsncmp(pItem->Condiment[i].auchPLUNo, MLD_NO_DISP_PLU_HIGH, NUM_PLU_LEN) <= 0) {
*                           continue;
*                       }
*
*           will change to the following:
*                   for (i = 0; i < usMaxChild; i++) {
*                       // check condiment PLU exist or not
*                       if (RflChkSpecialPluRange(pItem->Condiment[i].auchPLUNo, MLD_NO_DISP_PLU_LOW, MLD_NO_DISP_PLU_HIGH)) {
*                           continue;
*                       }
*           See also comments for special PLU values of:
*             - MLD_NO_DISP_PLU_LOW
*             - MLD_NO_DISP_PLU_HIGH
*             - MLD_NO_DISP_PLU_DUMMY
*             - MLD_NONSALESITEM_PLU
*===========================================================================
*/
int RflChkSpecialPluRange (CONST TCHAR *auchPLUNo, CONST TCHAR *auchMldSpecialPluLow, CONST TCHAR *auchMldSpecialPluHigh)
{
	int iResult = 0;  // default returned is false.

	if (auchMldSpecialPluLow && auchMldSpecialPluHigh) {
		iResult = (_tcsncmp(auchPLUNo, auchMldSpecialPluLow, NUM_PLU_LEN) >= 0 &&
					_tcsncmp(auchPLUNo, auchMldSpecialPluHigh, NUM_PLU_LEN) <= 0);
	} else if (auchMldSpecialPluLow) {
		iResult = (_tcsncmp(auchPLUNo, auchMldSpecialPluLow, NUM_PLU_LEN) >= 0);
	} else if (auchMldSpecialPluHigh) {
		iResult = (_tcsncmp(auchPLUNo, auchMldSpecialPluHigh, NUM_PLU_LEN) <= 0);
	}

	return iResult;
}

/*
*===========================================================================
** Format  : int  RflChkNoDisplayRange (TCHAR *auchPLUNo;
*
*   Output : 
*    Input : TCHAR    auchPLUNo              - 14 digit PLU number
*    InOut : none
** Return  : int       commparison result against MLD_NO_DISP_PLU_LOW and MLD_NO_DISP_PLU_HIGH
*                      = 0 - auchPLUNo is not in the range specified
*                      = 1 - auchPLUNo is in the range specified
*
** Synopsis: Check that a PLU number is in the Do Not Display PLU range of PLU numbers.
*            These are special PLU numbers that are used for underlying logic and are
*            not intended to be printed on a receipt or displayed on the terminal.
*            PLU numbers in this range are used to change the behavior of GenPOS.
*===========================================================================
*/
int RflChkIfNoDisplayRange (CONST TCHAR *auchPLUNo)
{
	return RflChkSpecialPluRange (auchPLUNo, MLD_NO_DISP_PLU_LOW, MLD_NO_DISP_PLU_HIGH);
}

/*
*===========================================================================
** Format  : int  RflChkIfDummyPlu (TCHAR *auchPLUNo;
*
*   Output :
*    Input : TCHAR    auchPLUNo              - 14 digit PLU number
*    InOut : none
** Return  : int       commparison result against MLD_NO_DISP_PLU_DUMMY
*                      = 0 - auchPLUNo is not the auchDummy value so probably valid PLU Number
*                      = 1 - auchPLUNo is the auchDummy value so end of the collection.
*
** Synopsis: Check that a PLU number is auchDummy or MLD_NO_DISP_PLU_DUMMY.
*            A comparison of a PLU number against auchDummy is often used to
*            to determine if iterating over a collection of PLU Numbers has
*            reached the end of the collection or not. auchDummy is an invalid
*            PLU Number value often used to mark the end of a collection.
*===========================================================================
*/
int RflChkIfDummyPlu(CONST TCHAR* auchPLUNo)
{
	return (_tcsncmp(auchPLUNo, MLD_NO_DISP_PLU_DUMMY, NUM_PLU_LEN) == 0);
}


/*
*===========================================================================
** Format  : VOID  RflGetPLUMnemo(UCHAR  *pszPLUMnem, USHORT  usPLUNo );
*
*   Output : UCHAR     *pszPLUMnem  -plu mnemonics
*    Input : USHORT    usPLUNo      -plu number
*   Output : UCHAR     *pszPLUMnem  -plu mnemonics
*    InOut : none
** Return  : none  
*
** Synopsis: This function provides the PLU mnemonic.
*            The function first tries to satisfy the PLU mnemonic request from the
*            PLU mnemonic cache in order to reduce the amount of overhead and delays
*            involved in talking to the Master Terminal, if we are a Satellite Terminal,
*            or accessing the PLU data base file.
*            If the PLU number is not in the cache then we do the fetching of the PLU
*            data from the PLU database file.
*===========================================================================
*/
static VOID RflGetPLUMnemo(TCHAR  *pszPLUMnem, TCHAR  *pszPLUMnemAlt, TCHAR  *auchPLUNo)
{
    PLUIF     Plif = {0};         /* for getting plu mnemonics */
	TCHAR     auchDummy[NUM_PLU_LEN + 1] = {0};

    if (_tcsncmp(auchPLUNo, auchDummy, NUM_PLU_LEN) != 0) {      /* to avoid storage search error 04/26/96 */
		/* 05/20/01 */

		// perform a lookup to see if we can retrieve the PLU mnemonic from the cache or not.
		if (TrnItemGetPLUMnemo(pszPLUMnem, pszPLUMnemAlt, auchPLUNo) == TRUE) return;

		// the PLU number is not in the cache so we will do the actual retrieve of the PLU information.
		// if the PLU retrieve works then we will update our cache for the future.

        _tcsncpy(Plif.auchPluNo, auchPLUNo, NUM_PLU_LEN);
        Plif.uchPluAdj  = 1;
        if (OP_PERFORM != CliOpPluIndRead(&Plif, 0) ) {
            /* set the PLU mnemonic as the PLU number if PLU record is not found */
            RflConvertPLU(Plif.ParaPlu.auchPluName, auchPLUNo);	/* not print c/d of velocity no, 09/11/01 */
            RflConvertPLU(Plif.ParaPlu.auchAltPluName, auchPLUNo);	/* not print c/d of velocity no, 09/11/01 */
        } else {
			TCHAR     auchPLUMnemo[STD_PLU_MNEMONIC_LEN + 1] = {0};
			TCHAR     auchPLUMnemoAlt[STD_PLU_MNEMONIC_LEN + 1] = {0};
			/* 05/20/01 */
			/* TAR 180320 */
			_tcsncpy(auchPLUMnemo, Plif.ParaPlu.auchPluName, STD_PLU_MNEMONIC_LEN);
			_tcsncpy(auchPLUMnemoAlt, Plif.ParaPlu.auchAltPluName, STD_PLU_MNEMONIC_LEN);
			TrnItemStoPLUMnemo(auchPLUMnemo, auchPLUMnemoAlt, auchPLUNo);    // update the cache with the mnemonic.
		}
    }

    if (pszPLUMnem) _tcsncpy( pszPLUMnem, Plif.ParaPlu.auchPluName, STD_PLU_MNEMONIC_LEN);
    if (pszPLUMnemAlt) _tcsncpy( pszPLUMnemAlt, Plif.ParaPlu.auchAltPluName, STD_PLU_MNEMONIC_LEN);
}

/*
*===========================================================================
** Format  : VOID  RflGetDeptMnemo(UCHAR  *pszDeptMnem, UCHAR  uchDeptNo);
*
*    Input : UCHAR     uchDeptNo      -Dpet number
*   Output : UCHAR     *pszDeptMnem   -Dept mnemonics
*    InOut : none
** Return  : none  
*
** Synopsis: This function read Dept mnemonic. 2172
*===========================================================================
*/
static VOID RflGetDeptMnemo(TCHAR  *pszDeptMnem, USHORT  usDeptNo)
{
	DEPTIF    Dpif = {0};

    Dpif.usDeptNo    = usDeptNo;
    CliOpDeptIndRead(&Dpif, 0);

    _tcsncpy(pszDeptMnem, Dpif.ParaDept.auchMnemonic, OP_DEPT_NAME_SIZE);
}

static struct {
	UCHAR   uchMajorClass;      // major class which identifies this item type
	USHORT  usItemSize;         // uncompressed data struct for the major class, size in bytes
	USHORT  usItemNoCmpSize;    // non-compressed portion of transaction record, size in bytes
	USHORT  usItemCmpSize;      // compressed portion of transaction record, size in bytes
} ItemSizeTable[] = {
	{CLASS_ITEMOPEOPEN, sizeof(ITEMOPEOPEN), 0, 0},
	{CLASS_ITEMTRANSOPEN, sizeof(ITEMTRANSOPEN), sizeof(TRANSTORAGETRANSOPENNON), sizeof(TRANSTORAGETRANSOPEN)},
	{CLASS_ITEMSALES, sizeof(ITEMSALES), sizeof(TRANSTORAGESALESNON), sizeof(TRANSTORAGESALES)},
	{CLASS_ITEMDISC, sizeof(ITEMDISC), sizeof(TRANSTORAGEDISCNON), sizeof(TRANSTORAGEDISC)},
	{CLASS_ITEMTOTAL, sizeof(ITEMTOTAL), sizeof(TRANSTORAGETRANSMININON), sizeof(TRANSTORAGETOTAL)},
	{CLASS_ITEMTENDER, sizeof(ITEMTENDER), sizeof(TRANSTORAGETENDERNON), sizeof(TRANSTORAGETENDER)},
	{CLASS_UIFREGMISC, sizeof(UIFREGMISC), 0, 0},                                                      // CLASS_UIFREGMISC is special class for UI.
	{CLASS_ITEMMISC, sizeof(ITEMMISC), sizeof(TRANSTORAGETRANSMININON), sizeof(TRANSTORAGEMISC)},
	{CLASS_ITEMMODIFIER, sizeof(ITEMMODIFIER), 0, 0},
	{CLASS_ITEMOTHER, sizeof(ITEMOTHER), sizeof(TRANSTORAGETRANSMININON), sizeof(TRANSTORAGEOTHER)},
	{CLASS_ITEMAFFECTION, sizeof(ITEMAFFECTION), sizeof(TRANSTORAGETRANSMININON), sizeof(TRANSTORAGEAFFECTION)},
	{CLASS_ITEMPRINT, sizeof(ITEMPRINT), sizeof(TRANSTORAGETRANSMININON), sizeof(TRANSTORAGEPRINT)},
	{CLASS_ITEMMULTI, sizeof(ITEMMULTI), sizeof(TRANSTORAGETRANSMININON), sizeof(TRANSTORAGEMULTICHECK)},
	{CLASS_ITEMTENDEREC, sizeof(ITEMTENDER), sizeof(TRANSTORAGETENDERNON), sizeof(TRANSTORAGETENDER)},
	{CLASS_ITEMCOUPON, sizeof(ITEMCOUPON), sizeof(TRANSTORAGECOUPONNON), sizeof(TRANSTORAGECOUPON)},
	{CLASS_ITEMPREVCOND, sizeof(ITEMSALES), sizeof(TRANSTORAGESALESNON), sizeof(TRANSTORAGESALES)},
	{CLASS_ITEMOPECLOSE, sizeof(ITEMOPECLOSE), sizeof(TRANSTORAGETRANSMININON), sizeof(TRANSTORAGEOPECLOSE)},
	{CLASS_ITEMTRANSCLOSE, sizeof(ITEMTRANSCLOSE), 0, 0},
	{CLASS_ITEMMODEIN, sizeof(ITEMREGMODEIN), 0, 0}
};


/*
 *
 *  Returns:     sizeof() the item data struct for the specific uchMajorClass or
 *               zero (0) if there is no match for the uchMajorClass.
 *
 *  Description: The following couple of functions are used to determine from
 *               the data provided the item class of a data item and the size of
 *               the data buffer used to contain the uncompressed item data.
 *
 *               RflGetItemClassLen() accepts the Major Class and returns the size
 *               of the struct used for that item data type when the item is uncompressed.
 *
 *               RflGetStorageItemClassLen() accepts a pointer to a data buffer that may
 *               be either uncompressed item data or compressed item data and then uses
 *               the correct offset to the uchMajorClass in the non-compressed portion of
 *               a transaction record which corresponds to the first two elements of every
 *               ITEM struct type to determine the ITEM struct size.
 *               By ITEM struct size is meant the size of a struct such as ITEMSALES, ITEMDISC, etc.
 *               and not the transaction record storage size.
*/
static USHORT  RflGetItemClassLen (UCHAR  uchMajorClass)
{
	USHORT  usBufferSize = 0;
	int     i;

	for (i = 0; i < ARRAYSIZEOF(ItemSizeTable); i++) {
		if (uchMajorClass == ItemSizeTable[i].uchMajorClass) {
			usBufferSize = ItemSizeTable[i].usItemSize;
			break;
		}
	}

#if  defined(_DEBUG) || defined(DEBUG)
	// this NHPOS_ASERT() is also triggered by a CANCEL key so lets don't clutter up the ASSRTLOG
	// in the field when the Operator does CANCEL.
	NHPOS_ASSERT(usBufferSize > 0);
#endif
	return usBufferSize;
}

// determine item data struct size for uncompressed data by specifying
// a pointer to a buffer containing data with a pointer starting to the
// first byte of the item data. For instance this may be either a buffer
// of ITEMSALES or TRANSTORAGESALESNON since the first part of either of
// these structs are non-compressed data with the uchMajorClass, etc.
USHORT  RflGetStorageItemClassLen (CONST VOID *pItemData)
{
	return RflGetItemClassLen (ITEMSTORAGENONPTR(pItemData)->uchMajorClass);
}

// determine item data struct size for a transaction record that is read
// from the transaction file. offset of one (1) is to step over non-compressed
// data length to get to the uchMajorClass element of the non-compressed data.
USHORT  RflGetStorageTranRecordItemClassLen (CONST VOID *pTranRecData)
{
	return RflGetItemClassLen (TRANSTORAGEDATAPTR(pTranRecData)->uchMajorClass);
}

// determine the length of a transaction record fetched from a transaction data file.
// these records contain both the non-compressed and compressed data segments.
USHORT  RflGetStorageTranRecordLen (CONST VOID *pTranRecData)
{
	CONST UCHAR *puchWork = pTranRecData;

    /*----- Increment Read Pointer -----*/
    return (*puchWork + *(USHORT *)(puchWork + *puchWork));
}

// determine item data struct size for raw data as read from a transaction data file.
// the raw data record contains in the first byte the length of the uncompressed data
// so we must step over the uncompressed data length to get to the first byte of the
// uncompressed data which is the uchMajorClass specifier indicate the type of data
// contained in the record.
typedef struct {
	USHORT  usItemLen;      // length when uncompressed or size of ITEM type struct needed for this data such as sizeof(ITEMSALES)
	USHORT  usNonCmpLen;    // length of struct of uncompressed segment of a compressed item record or size of trans type struct such as sizeof(TRANSTORAGESALESNON)
	USHORT  usCmpLen;       // length of struct of compressed segment of a compressed item record (the data when uncompressed is of TRANS type struct such as sizeof(TRANSTORAGESALES))
	USHORT  usOffsetToCmp;  // offset in bytes to beginning of compressed segment of compressed item record
	USHORT  usTotalLen;     // used for offset of next record. total length of the compressed item record adding both non-compressed and compressed lengths together.
} RflRawStorageClassLen;

#if 0

static RflRawStorageClassLen  RflGetItemStorageClassLen (UCHAR  uchMajorClass, UCHAR *uchBuffer)
{
	RflRawStorageClassLen  len = {0};
	int     i;

	for (i = 0; i < ARRAYSIZEOF(ItemSizeTable); i++) {
		if (uchMajorClass == ItemSizeTable[i].uchMajorClass) {
			len.usItemLen = ItemSizeTable[i].usItemSize;           // size of the struct for this Major Class
			len.usNonCmpLen = ItemSizeTable[i].usItemNoCmpSize;    // size of the struct for non-compressed part of transaction record
			len.usCmpLen = ItemSizeTable[i].usItemCmpSize;         // size of the struct for compressed part of transaction record
			len.usOffsetToCmp = len.usNonCmpLen + sizeof(USHORT);  // non-compressed struct length plus size of USHORT value of compressed length
			len.usTotalLen = 0;   // this value must be calculated after compressing a particular item record
			break;
		}
	}

#if  defined(_DEBUG) || defined(DEBUG)
	// this NHPOS_ASERT() is also triggered by a CANCEL key so lets don't clutter up the ASSRTLOG
	// in the field when the Operator does CANCEL.
	NHPOS_ASSERT(len.usNonCmpLen > 0);
#endif
	return len;
}
#endif

RflRawStorageClassLen  RflGetRawStorageClassLen (CONST VOID *pRawData)
{
	CONST UCHAR  *puchRead = pRawData;
	RflRawStorageClassLen  len = {0};

	// calculate or retrieve the various useful lengths for a compressed data record.
	// a compressed data record is the data record as stored in a transaction data file.
	// it is composed of a non-compressed segment and a compressed segment. the length
	// stored for the compressed segment includes the size of the part of the record
	// containing the compressed segment length which is a USHORT so we need to adjust for that.
	len.usNonCmpLen = puchRead[0];                               // offset in bytes to start of length of the non-compressed data part of the record
	len.usCmpLen = *( (USHORT *)( &puchRead[puchRead [0]] ) );   // number of bytes of the compressed data part of the record
	len.usTotalLen = len.usNonCmpLen + len.usCmpLen;             // total record length in bytes, offset to following record. See TrnSplRetLength()
	len.usOffsetToCmp = len.usNonCmpLen + sizeof( USHORT );      // offset in bytes to where compressed data starts after the length field
	if (len.usCmpLen > sizeof(USHORT)) {
		// adjust our returned compressed length to remove size of the area containing the length.
		len.usCmpLen -= sizeof( USHORT );
	}
	if (len.usNonCmpLen > sizeof(UCHAR)) {
		// adjust our returned non-compressed length to remove size of the area containing the length.
		len.usNonCmpLen -= sizeof( UCHAR );
	}
	// we use a default of ITEMSALES because so much of the source just allocates an ITEMSALES
	// struct to receive the uncompressed item data by default. ITEMSALES was once the largest of
	// the various item data types.
	len.usItemLen = RflGetItemClassLen (puchRead[1]);
	if (len.usItemLen == 0) len.usItemLen = sizeof(ITEMSALES);

	return len;
}

static VOID RflGetSalesItem( VOID *puchDest, CONST UCHAR *puchRead, SHORT sType, RflRawStorageClassLen *precLen )
{
	ITEMSALES          *pItemSales = puchDest;
	TRANSTORAGESALES    stsale = {0};     /* buffer for decompress */ 
    USHORT              i;                /* */ 

	/* decompress data  */                                          
	RflUnZip(&stsale, sizeof(stsale), puchRead + precLen->usOffsetToCmp, precLen->usCmpLen);

	/* --  formats structure ITEMSALES -- */
	pItemSales->lUnitPrice   = stsale.lUnitPrice;
	pItemSales->uchAdjective = stsale.uchAdjective;    // Adjective number. See RflAdjVariation().
	pItemSales->fbModifier   = stsale.fbModifier;    
	pItemSales->fbModifier2   = stsale.fbModifier2;    
	memcpy( pItemSales->aszNumber, stsale.aszNumber, sizeof(stsale.aszNumber));
                                           
	pItemSales->ControlCode = stsale.ControlCode;
	pItemSales->uchPM = stsale.uchPM;                 /* price multiple, 2172 */
	pItemSales->usLinkNo = stsale.usLinkNo;           /* link no. 2172 */
	pItemSales->usFamilyCode = stsale.usFamilyCode;   /* family code 2172 See comments in function TrnStoIsUPCCouponItem() about family code. */
	pItemSales->uchGroupNumber = 0;                   /* OEP Group number is not stored. */
	pItemSales->uchTableNumber = stsale.uchTableNumber;         // OEP table row number
	pItemSales->uchDiscountSignifier = stsale.uchDiscountSignifier;
	pItemSales->usFor = stsale.usFor;
	pItemSales->usForQty = stsale.usForQty;

	pItemSales->uchColorPaletteCode = stsale.uchColorPalette;	//colorpalette-changes
	pItemSales->uchHourlyOffset = stsale.uchHourlyOffset;	//Hourly total block offset
	pItemSales->usTareInformation = stsale.usTareInformation;	//tare information for specific PLU.
	pItemSales->blPrecedence = stsale.blPrecedence;	        //Precedence allowed?
	pItemSales->usReasonCode = stsale.usReasonCode;	//a reason code associated with this operator action.

	memset (pItemSales->aszMnemonic, 0, sizeof (pItemSales->aszMnemonic));          // NUM_DEPTPLU
	memset (pItemSales->aszMnemonicAlt, 0, sizeof (pItemSales->aszMnemonicAlt));    // NUM_DEPTPLU

	/* -- get mnemonics -- */
	if ( pItemSales->uchMinorClass == CLASS_DEPT
		 || pItemSales->uchMinorClass == CLASS_DEPTITEMDISC
		 || pItemSales->uchMinorClass == CLASS_DEPTMODDISC ) {

		if (sType == RFL_WITH_MNEM) {
			RflGetDeptMnemo(pItemSales->aszMnemonic, pItemSales->usDeptNo);
		}
	} else if ( pItemSales->uchMinorClass == CLASS_ITEMORDERDEC) {
		// if this is an Order Declare then we are going to return the Order Declare mnemonic as the mnemonic
		// we do this regardless of whether sType is RFL_WITH_MNEM or RFL_WITHOUT_MNEM since the data is readily
		// available and does not require any kind of a lookup.
		memcpy( pItemSales->aszMnemonic, &(stsale.aszNumber[STD_OD_ASZNUMBER_INDEX]), sizeof(pItemSales->aszMnemonic));
		pItemSales->aszNumber[STD_OD_ASZNUMBER_INDEX][0] = 0;

		// In order to allow edit of an Order Declare by only a change of the uncompressed portion of the ITEMSALES
		// record, we are storing the Order Declare number in the usDeptNo field, which is part of the
		// uncompressed portion of the record, TRANSTORAGESALESNON.
		// On an umcompress of ITEMSALES data we must set uchAdjective with the current Order Declare number.
		//    Richard Chambers, Dec-21-2018
		pItemSales->uchAdjective = pItemSales->usDeptNo;
	} else {
		if (sType == RFL_WITH_MNEM) {
			RflGetPLUMnemo(pItemSales->aszMnemonic, pItemSales->aszMnemonicAlt, pItemSales->auchPLUNo);
		}
	}

	memcpy(pItemSales->auchPrintModifier, stsale.auchPrintModifier, sizeof(stsale.auchPrintModifier));
	pItemSales->fsPrintStatus           = stsale.fsPrintStatus;        
   
	if(stsale.uchCondNo > STD_MAX_COND_NUM)
	{
		char    aszErrorBuffer[128];
		sprintf(aszErrorBuffer,"uchCondNo above STD_NUM_COND_MAX, uchCondNo = %d",stsale.uchCondNo);
		NHPOS_ASSERT_TEXT(0,aszErrorBuffer);
		stsale.uchCondNo = 0;
	}

	if(stsale.uchPrintModNo > STD_MAX_COND_NUM)
	{
		char    aszErrorBuffer[128];
		sprintf(aszErrorBuffer,"uchPrintModNo above STD_NUM_COND_MAX, uchCondNo = %d",stsale.uchPrintModNo);
		NHPOS_ASSERT_TEXT(0,aszErrorBuffer);
		stsale.uchPrintModNo = 0;
	}
	
	pItemSales->uchPrintModNo           = stsale.uchPrintModNo;        
	pItemSales->uchCondNo               = stsale.uchCondNo;            
	pItemSales->uchChildNo              = stsale.uchChildNo;

	/* -- get condiment -- */
	for (i = 0; i < (stsale.uchChildNo + stsale.uchCondNo + stsale.uchPrintModNo); i++) {
		_tcsncpy(pItemSales->Condiment[i].auchPLUNo, stsale.Condiment[i].auchPLUNo, NUM_PLU_LEN);
		pItemSales->Condiment[i].usDeptNo = stsale.Condiment[i].usDeptNo; /* 2172 */
		pItemSales->Condiment[i].uchPrintPriority = stsale.Condiment[i].uchPrintPriority; /* add */
		pItemSales->Condiment[i].lUnitPrice = stsale.Condiment[i].lUnitPrice;
		pItemSales->Condiment[i].uchAdjective = stsale.Condiment[i].uchAdjective;
		pItemSales->Condiment[i].uchCondColorPaletteCode = stsale.Condiment[i].uchCondColorPaletteCode;

		pItemSales->Condiment[i].ControlCode = stsale.Condiment[i].ControlCode;

		pItemSales->Condiment[i].aszMnemonic[0] = '\0';
		pItemSales->Condiment[i].aszMnemonicAlt[0] = '\0';
	}

	if (sType == RFL_WITH_MNEM) {
		for (i = 0; i < (stsale.uchChildNo + stsale.uchCondNo + stsale.uchPrintModNo); i++) {
			RflGetPLUMnemo(pItemSales->Condiment[i].aszMnemonic, pItemSales->Condiment[i].aszMnemonicAlt, pItemSales->Condiment[i].auchPLUNo);
		}
	}

	pItemSales->uchRate         = stsale.uchRate;
	pItemSales->lDiscountAmount = stsale.lDiscountAmount;
	pItemSales->fbStorageStatus = stsale.fbStorageStatus;
}


/*
*===========================================================================
** Format  : VOID  RflGetCouponItem( UCHAR *puchDest,
*                                    UCHAR *puchSource,
*                                    SHORT sType )
*
*    Input : UCHAR  *puchDest   :   address of destination buffer
*            UCHAR  *puchSource :   address of source item
*            SHORT  sType       :   RFL_WITH_MNEM
*                               :   RFL_WITHOUT_MNEM
*   Output : UCHAR  *puchDest   :   address of destination buffer
*    InOut : none
** Return  : none  
*
** Synopsis: This function decompress coupon data and stores it to destination
*            address, and retrieves coupon mnemonic with CliOp*** function.
*
*            See function TrnStoCouponComp() for the coupon compression.
*===========================================================================
*/
static VOID RflGetCouponItem( UCHAR *puchDest, CONST UCHAR *puchSource, SHORT sType, RflRawStorageClassLen *precLen )
{
    USHORT              usLockHnd;      /* lock handle for CliOp*** function */
	TRANSTORAGECOUPON   TrnCoupon = {0};      /* work buffer for decompressed data */
    ITEMCOUPON          *pCoupon = ( ITEMCOUPON * )puchDest;       /* address of destination buffer */

    /* --- decompress coupon data, and store to work buffer --- */
    RflUnZip( &TrnCoupon, sizeof( TrnCoupon ), (puchSource + precLen->usOffsetToCmp), precLen->usCmpLen);

    /* --- store decompressed data to destination buffer --- */
    pCoupon->lAmount            = TrnCoupon.lAmount;
    pCoupon->lDoubleAmount      = TrnCoupon.lDoubleAmount;
    pCoupon->lTripleAmount      = TrnCoupon.lTripleAmount;
    pCoupon->fbModifier         = TrnCoupon.fbModifier;
    pCoupon->fbStatus[ 0 ]      = TrnCoupon.fbStatus[ 0 ];
    pCoupon->fbStatus[ 1 ]      = TrnCoupon.fbStatus[ 1 ];
    pCoupon->fsPrintStatus      = TrnCoupon.fsPrintStatus;
    pCoupon->uchNoOfItem        = TrnCoupon.uchNoOfItem;
    _tcsncpy(pCoupon->aszMnemonic, TrnCoupon.aszMnemonic, STD_DEPTPLUNAME_LEN);   /* saratoga */
    _tcsncpy(pCoupon->auchPLUNo, TrnCoupon.auchPLUNo, NUM_PLU_LEN);   /* saratoga */
    pCoupon->usDeptNo           = TrnCoupon.usDeptNo;               /* saratoga */
    pCoupon->uchAdjective       = TrnCoupon.uchAdjective;           /* saratoga */
    pCoupon->fbStorageStatus    = TrnCoupon.fbStorageStatus;

	pCoupon->uchHourlyOffset	= TrnCoupon.uchHourlyOffset;	// RflGetCouponItem() Hourly Total bucket for when the coupon was rung up.
	pCoupon->usBonusIndex		= TrnCoupon.usBonusIndex;		// RflGetCouponItem() SR 157 Bonus totals to 100 JHHJ

    _tcsncpy( pCoupon->aszNumber, TrnCoupon.aszNumber, NUM_NUMBER );

    if ( sType == RFL_WITH_MNEM ) { /* function type is inquiry mnemonic */
        if (pCoupon->uchCouponNo) {
			CPNIF    CouponIF;       /* structure for I/F CliOp*** function */

            /* --- retrieve coupon mnemonic --- */
            CouponIF.uchCpnNo = pCoupon->uchCouponNo;
            usLockHnd         = 0;
            CliOpCpnIndRead( &CouponIF, usLockHnd );
            memset( pCoupon->aszMnemonic, 0x00, sizeof(pCoupon->aszMnemonic) );
            _tcsncpy( pCoupon->aszMnemonic, CouponIF.ParaCpn.aszCouponMnem, STD_CPNNAME_LEN );
        } else {
            /* UPC Coupon */
            RflGetTranMnem ( pCoupon->aszMnemonic, TRN_VCPN_ADR);
        }
    }
}

/*
*===========================================================================
** Format  : USHORT RflGetStorageItem(VOID *pDest, VOID *pSource);
*               
*    Input : VOID      *pSource    -start to read pointer
*            SHORT     sType       -RFL_WITH_MNEM
*                                  -RFL_WITHOUT_MNEM
*   Output : VOID      *pDest      -destination buffer address
*    InOut : none
** Return  : USHORT    usReadLen   -read length   
*
** Synopsis: This function gets one item that is in storage.
*
*  Source buffer has following structure  
*  +-----+-----+-----+----------+--------------- - - - 
*  |Len1 |Major|Minor|Len2      |Compressed data
*  |     |     |     |          |
*  +-----+-----+-----+----------+-------------- - - - 
*    Len1  = sizeof(Len1 + Major + Minor)
*    Len2  = sizeof(Len2 + compressed data )
*
*  Source buffer(ITEMSALES) has following structure  
*  +-----+-----+-----+----------+----------+----------------- 
*  |Len1 |Major|Minor|PLU NO    |Dept NO   |Qty                
*  |     |     |     |          |          |                   
*  +-----+-----+-----+----------+----------+-----------------
*                   -+---------------------+----------+---------------- - - - 
*                    |Product              |Len2      | Compressed data
*                    |                     |          |
*                   -+---------------------+----------+---------------- - - - 
*
*    Len1  = sizeof(Len1 + Major + Minor + PluNo + DeptNo + Qty + product)
*    Len2  = sizeof(Len2 + compressed data )
*
*                   WARNING:  Any changes made to the TRANSTORAGESALES struct
*                   and the ITEMSALES struct must be reflected in this
*                   uncompression function, RflGetStorageItemp(), as
*                   well as in the compression function TrnStoSalesCom().
*
*        WARNING: There are many places in the source code which assume that an ITEMSALES struct
*                 is the largest, in terms of number of bytes of memory used, of any of the 
*                 item type structs (ITEMSALES, ITEMTENDER, ITEMDISC, etc.) however this
*                 may not always be the case. Use struct ITEMDATASIZEUNION instead.
*===========================================================================
*/
USHORT RflGetStorageItem(VOID *pDest, CONST VOID *pSource, SHORT sType)
{
          UCHAR   *puchWrite  = pDest;    /* current write point */
    CONST UCHAR   *puchRead  = pSource;   /* current read point*/
	RflRawStorageClassLen recLen = RflGetRawStorageClassLen(puchRead);

	NHPOS_ASSERT(recLen.usNonCmpLen > 0);
	NHPOS_ASSERT(recLen.usCmpLen < recLen.usItemLen);

    /* write non_compressed part to dest. buffer (1 for Len1 size) */
	if (recLen.usNonCmpLen > 0) {
		memcpy( puchWrite, puchRead + 1, recLen.usNonCmpLen );
		puchWrite += recLen.usNonCmpLen;       /* increment write point to beginning of compressed data area */
	}

	// first byte is noncompressed data length and second and third bytes are uchMajorClass and uchMinorClass
	// which are standard non-compressed data for all transaction data records from transaction file.
    if ( TRANSTORAGEDATAPTR(puchRead)->uchMajorClass == CLASS_ITEMCOUPON ) {
        /* --- decompress data and retreive coupon mnemonic --- */
        RflGetCouponItem ( pDest, pSource, sType, &recLen );
	} else if ( TRANSTORAGEDATAPTR(puchRead)->uchMajorClass == CLASS_ITEMSALES ) {
        /* --- decompress data and retreive coupon mnemonic --- */
        RflGetSalesItem ( pDest, pSource, sType, &recLen );
    } else {
		/* decompress data for other item types that do not require moving data around */                                          
		RflUnZip(puchWrite, (USHORT)(recLen.usItemLen - recLen.usNonCmpLen), puchRead + recLen.usOffsetToCmp, recLen.usCmpLen);
    }

    return( recLen.usTotalLen );  /* return actual record length to provide offset to following transaction data record */
}

/*
*===========================================================================
** Format  : USHORT RflGetStorageItemRequire(UCHAR uchMajorClass, VOID *pDest, VOID *pSource);
*               
*    Input : UCHAR     uchMajorClass  - required major class
*            VOID      *pSource       -start to read pointer
*            SHORT     sType          -RFL_WITH_MNEM
*                                     -RFL_WITHOUT_MNEM
*   Output : VOID      *pDest         -destination buffer address
*    InOut : none
** Return  : USHORT    usReadLen      -read length or zero if major class not matched.
*
** Synopsis: This function gets the uncmpressed item data from a transaction item data record.
*            However before attempting the uncompress, it checks that the major class specified
*            in the non-compressed section of the transaction data record matches the specified
*            major class. if there is not a match then it does not perform an uncompress.
*
*            This function is intended to be used in places where a particular major class is assumed
*            however there is a possibility that the transaction data record in fact has some other
*            type of data instead.
*/
USHORT RflGetStorageItemRequire(UCHAR uchMajorClass, VOID *pDest, CONST VOID *pSource, SHORT sType)
{
	USHORT  usRetLen = 0;

	if (TRANSTORAGEDATAPTR(pSource)->uchMajorClass == uchMajorClass) {
		usRetLen = RflGetStorageItem (pDest, pSource, sType);
	}

	return usRetLen;
}

/*
*===========================================================================
** Format   : BOOL RflIsSalesItemDisc( UCHAR *puchItem )
*
*    Input  : UCHAR *puchItem - address of item data to determine
*   Output  : none
*    InOut  : none
** Return   : TRUE  -   item is sales item with item discount
*             FALSE -   item is not sales item with item discount
*
** Synopsis : 
*       determine specified item is sales item with item discount.
*       single function centralizing test for following functions:
*          - PrtIsSalesIDisc()
*          - MldIsSalesIDisc()
*===========================================================================
*/
BOOL RflIsSalesItemDisc( VOID *puchItem )
{
	// we expect that the data buffer is ITEMSALES, ITEMDISC, etc. and is not
	// a transaction data record from a transaction file so first byte is the
	// uchMajorClass variable.
    if ( ((UCHAR *)puchItem)[ 0 ] == CLASS_ITEMSALES ) {
		// look at the second byte, the uchMinorClass variable.
        switch ( ((UCHAR *)puchItem)[ 1 ] ) {
			case CLASS_DEPTITEMDISC:
			case CLASS_PLUITEMDISC:
			case CLASS_SETITEMDISC:
			case CLASS_OEPITEMDISC:
				return ( TRUE );
				break;

			default:
				break;
        }
    }
    return ( FALSE );
}


/*
 * Description: The PLU and Department records contain data that is both similar between the
 *              the two as well as unique to one or the other. Item Sales records contain most of
 *              the data contained in the PLU record as well as some additional data.
 * 
 *              Basically a Department record is a subset of a PLU record and a PLU record is
 *              a subset of an Item Sales record.
 *
 *              There are several PLU and Department characteristics or control codes that are
 *              contained in both records of these two entities. These characteristics are also
 *              copied to an Item Sales when it is created from either PLU data or Department data.
 *              The format for the array containing the bit map for the control codes varies between
 *              the three record types making conversion from one record to another complex.
 * 
 *              The actual data items such as Print Priority or Tare Information that each of the
 *              three records may or may not have may have slightly different variable names
 *              in the different structs. For Item Sales there is also the corresponding transaction
 *              file storage record which must also be considered when doing maintenance.
 * 
 *              The following functions are intended to be used to replace duplicated/cloned code
 *              that transforms/converts/moves data from a PLU record or a Department record to
 *              an Item record. There are also functions to convert/move data from a Department record
 *              to a PLU record.
 * 
 *              What complicates these transformations/conversions/moves is:
 *                - some data items in PLU and Item records is not in Department records
 *                - differences in control bits between PLU and Item records
 *                - differences in naming of member variables and struct layout differences
 *
 *  WARNING: It appears that only array elements 0 through 3 have the same bit map and representation
 *           between PLU_CONTROL and OPDEPT_PARAENTRY.  See function RptPLUByDEPT().
 *
 *  WARNING: It appears that only array elements 0 through 4 have the same bit map and representation
 *           between PLU_CONTROL and ITEMCONTCODE (ITEMSALES). See function ItemSalesSetMenu().
*/

#define PROVIDE_BIT_MAP_VALUES 0
#if PROVIDE_BIT_MAP_VALUES
	// Following tables are to make it easy to locate the bit masks for the various control settings and to
	// show the differences between Department, PLU, and Item Sales data structs.
	//    auchContOther            [0]          [1]             [2]          [3]             [4]               [5]             [6]                [7]
static	UCHAR  mapDeptValues[] = { PLU_MINUS, PLU_AFFECT_TAX1, PLU_SCALABLE, PLU_NOT_BONUS, PLU_SND_KITCH5 };
static	UCHAR  mapPluValues[] =  { PLU_MINUS, PLU_AFFECT_TAX1, PLU_SCALABLE, PLU_NOT_BONUS, PLU_PROHIBIT_VAL1, PLU_SND_KITCH5, PLU_ALLOW_0_TEND };
static	UCHAR  mapItemValues[] = { PLU_MINUS, PLU_AFFECT_TAX1, PLU_SCALABLE, PLU_NOT_BONUS, PLU_PROHIBIT_VAL1, ITM_SALES_HOURLY, PLU_SND_KITCH5, PLU_ALLOW_0_TEND };
#endif

/*
*===========================================================================
** Format   : int RflDeptStatusToPluStatus( UCHAR *puchItem )
*
*    Input  : UCHAR *puchItem - address of item data to determine
*   Output  : none
*    InOut  : none
** Return   : 0 -   PLU has Use Department set
*             1 -   PLU does not have Use Department set, PLU_HASH by Department
*
** Synopsis : Transfer the PLU Status codes indicating PLU parameters
*             from a Department into the PLU. This function is normally
*             used for initializing a PLU with Department status codes
*             when the Use Department Settings status bit is set for the PLU.
* 
*   NOTE:     The Use Department Settings checkbox in the PEP PLU Control Settings
*             governs only the control settings and not other PLU data that can also
*             be specified for a Department. Other Department data is used by PLU building up.
*             The PLU building up functionality is an option that is enabled with MDC 296 Bit B.
*             See function ItemSalesPLUBuilding().
* 
*   WARNING: This function is for copying Department Status Bits array into a PLU Status
*            Bits array. The ITEMSALES struct has PLU Status bits however some of those
*            are in different members of the Status Bits array than they are in the PLU
*            Status Bits array. ITEMSALES also has Status Bits reflecting MDC bit settings
*            such as pItemSales->ControlCode.auchPluStatus[5] |= (ITM_SALES_HOURLY | ITM_HASH_FINANC).
*              - pItemSales->ControlCode.auchPluStatus[6] = DeptRecRcvBuffer.ParaDept.auchControlCode[4]
*              - pPluIf->ParaPlu.ContPlu.auchContOther[5] = pDeptIf->ParaDept.auchControlCode[4]
*===========================================================================
*/
int RflDeptStatusToPluStatusIfDeptCtl(UCHAR auchContOther[OP_PLU_CONT_OTHER], CONST UCHAR auchControlCode[OP_DEPT_CONT_CODE_SIZE])
{
	int iRet;

	// See comments preceeding definition for the struct PLU_CONTROL for a discussion
	// on the differences in the control code and status bits of ITEMSALES, OPPLU_PARAENTRY, and OPDEPT_PARAENTRY.
	// NOTE: See function ItemSalesSetupStatus() which performs some kind of sanity check
	//        on the status bits.
	if (auchContOther[2] & PLU_USE_DEPTCTL) {
		auchContOther[0] = auchControlCode[0];    /* Copy Bit Status 0, See PLU_MINUS etc. */
		auchContOther[1] = auchControlCode[1];    /* Copy Bit Status 1, See PLU_AFFECT_TAX1 etc. */
		auchContOther[2] = auchControlCode[2];    /* Copy Bit Status 2, See PLU_SCALABLE etc. */
		auchContOther[3] = auchControlCode[3];    /* Copy Bit Status 3, See PLU_NOT_BONUS etc. */
		// auchContOther[4] contains the bits for Adjective prohibitions in PLU and not in Dept. See PLU_PROHIBIT_VAL1, etc.
		/* --- increase control code at R3.1 --- */
		auchContOther[5] = auchControlCode[4];    /* Copy Bit Status 5, CRT No5 - No 8, sales restriction, See PLU_SND_KITCH5 */
		iRet = 0;
	}
	else {
		/* FOR HASH DEPT/ PLU. See the comments titled What is a Hash Department in rptdept.c */
		// set the PLU_HASH status bit in the PLU according to what the Department setting is.
		auchContOther[2] = (auchContOther[2] & ~PLU_HASH) | (auchControlCode[2] & PLU_HASH);
		iRet = 1;
	}

	return iRet;
}

int RflDeptStatusToItemSalesStatusIfDeptCtl(UCHAR auchPluStatus[ITM_PLU_CONT_OTHER], CONST UCHAR auchControlCode[OP_DEPT_CONT_CODE_SIZE])
{
	int iRet;

	// See comments preceeding definition for the struct PLU_CONTROL for a discussion
	// on the differences in the control code and status bits of ITEMSALES, OPPLU_PARAENTRY, and OPDEPT_PARAENTRY.
	// NOTE: See function ItemSalesSetupStatus() which performs some kind of sanity check
	//        on the status bits.
	if (auchPluStatus[2] & PLU_USE_DEPTCTL) {
		// copy the control codes/status codes that are common, OP_PLU_SHARED_STATUS_LEN
		auchPluStatus[0] = auchControlCode[0];    /* Copy Bit Status 0, See PLU_MINUS etc. */
		auchPluStatus[1] = auchControlCode[1];    /* Copy Bit Status 1, See PLU_AFFECT_TAX1 etc. */
		auchPluStatus[2] = auchControlCode[2];    /* Copy Bit Status 2, See PLU_SCALABLE etc. */
		auchPluStatus[3] = auchControlCode[3];    /* Copy Bit Status 3, See PLU_NOT_BONUS etc. */
		// auchPluStatus[4] contains the bits for Adjective prohibitions in PLU and not in Dept. See PLU_PROHIBIT_VAL1, etc.
		// auchPluStatus[5] -> copy of certain MDC control data
		/* --- increase control code at R3.1 --- */
		auchPluStatus[PLU_CONTROLCODE_ADR_6] = auchControlCode[4];    /* Copy Bit Status 6, CRT No5 - No 8, sales restriction, See PLU_SND_KITCH5 */
		iRet = 0;
	}
	else {
		/* FOR HASH DEPT/ PLU. See the comments titled What is a Hash Department in rptdept.c */
		// set the PLU_HASH status bit in the ITEMSALES PLU data according to what the Department setting is.
		auchPluStatus[2] = (auchPluStatus[2] & ~PLU_HASH) | (auchControlCode[2] & PLU_HASH);
		iRet = 1;
	}

	return iRet;
}

int RflPluStatusToItemSalesStatus(UCHAR auchPluStatus[ITM_PLU_CONT_OTHER], CONST UCHAR auchContOther[OP_PLU_CONT_OTHER])
{
	// See comments preceeding definition for the struct PLU_CONTROL for a discussion
	// on the differences in the control code and status bits of ITEMSALES, OPPLU_PARAENTRY, and OPDEPT_PARAENTRY.
	// copy the control codes/status codes that are common, OP_PLU_SHARED_STATUS_LEN
	auchPluStatus[0] = auchContOther[0];    /* Copy Bit Status 0, See PLU_MINUS etc. */
	auchPluStatus[1] = auchContOther[1];    /* Copy Bit Status 1, See PLU_AFFECT_TAX1 etc. */
	auchPluStatus[2] = auchContOther[2];    /* Copy Bit Status 2, See PLU_SCALABLE etc. */
	auchPluStatus[3] = auchContOther[3];    /* Copy Bit Status 3, See PLU_NOT_BONUS etc. */
	auchPluStatus[4] = auchContOther[4];    /* bits for Adjective prohibitions in PLU and not in Dept. See PLU_PROHIBIT_VAL1, etc. */
	// auchPluStatus[5] -> copy of certain MDC control data
	/* copy control code - remember ITEMSALES ControlCode.auchPluStatus[5] used for ItemSales status info */
	// auchPluStatus[6] -> CRT No5 - No 8 see ItemSendKdsSetCRTNo()
	memcpy(auchPluStatus + 6, auchContOther + OP_PLU_ITEM_SHARED_STATUS_LEN, OP_PLU_OPTIONS_STATUS_LEN);
	// auchPluStatus[7] -> allow zero tender, gift card or e-payment

	return 0;
}

int RflDeptStatusToItemSalesStatus(UCHAR auchPluStatus[ITM_PLU_CONT_OTHER], CONST UCHAR auchContOther[OP_DEPT_CONT_CODE_SIZE])
{
	// See comments preceeding definition for the struct PLU_CONTROL for a discussion
	// on the differences in the control code and status bits of ITEMSALES, OPPLU_PARAENTRY, and OPDEPT_PARAENTRY.
	// OP_DEPT_ITEM_SHARED_STATUS_LEN      //  bytes [0] thru [3]
	auchPluStatus[0] = auchContOther[0];    /* Copy Bit Status 0, See PLU_MINUS etc. */
	auchPluStatus[1] = auchContOther[1];    /* Copy Bit Status 1, See PLU_AFFECT_TAX1 etc. */
	auchPluStatus[2] = auchContOther[2];    /* Copy Bit Status 2, See PLU_SCALABLE etc. */
	auchPluStatus[3] = auchContOther[3];    /* Copy Bit Status 3, See PLU_NOT_BONUS etc. */
	// auchPluStatus[4] -> adjective control data such as PLU_IMP_ADJKEY_VAL1, etc.
	// auchPluStatus[5] -> copy of certain MDC control data
	auchPluStatus[6] = auchContOther[4];  /* CRT No5 - No 8 see ItemSendKdsSetCRTNo() */
	// auchPluStatus[7] -> Gift card and other quantity constraints

	return 0;
}

/*
*  RflDeptDataToPluData() copies not only the Control Code bits from Department to PLU,
*  it also initializes the PLU data using the Department data.
* 
*  NOTE: It appears this should only be used by PLU building up functionality. PLU building up
*        allows for a new PLU number to be created on the fly when a PLU number is used that
*        is not in the PLU database. The PLU building up functionality is an option that
*        is enabled with MDC 296 Bit B. See function ItemSalesPLUBuilding().
*/
int RflDeptDataToPluData(OPPLU_PARAENTRY *ParaPlu, CONST OPDEPT_PARAENTRY  *ParaDept)
{
	int iRet = 0;  // indicate we have changed the PLU data.

	// See comments preceeding definition for the struct PLU_CONTROL for a discussion
	// on the differences in the control code and status bits of ITEMSALES, OPPLU_PARAENTRY, and OPDEPT_PARAENTRY.
	// NOTE: See function ItemSalesSetupStatus() which performs some kind of sanity check
	//        on the status bits.
	ParaPlu->ContPlu.auchContOther[0] = ParaDept->auchControlCode[0];    /* Copy Bit Status 0, See PLU_MINUS etc. */
	ParaPlu->ContPlu.auchContOther[1] = ParaDept->auchControlCode[1];    /* Copy Bit Status 1, See PLU_AFFECT_TAX1 etc. */
	ParaPlu->ContPlu.auchContOther[2] = ParaDept->auchControlCode[2];    /* Copy Bit Status 2, See PLU_SCALABLE etc. */
	ParaPlu->ContPlu.auchContOther[3] = ParaDept->auchControlCode[3];    /* Copy Bit Status 3, See PLU_NOT_BONUS etc. */
	// ParaPlu->ContPlu.auchContOther[4] =                               /* copy Bit Status 4, See PLU_IMP_ADJKEY_VAL1, etc. */
	/* --- increase control code at R3.1 --- */
	ParaPlu->ContPlu.auchContOther[5] = ParaDept->auchControlCode[4];    /* Copy Bit Status 5, CRT No5 - No 8, sales restriction, See PLU_SND_KITCH5 */
		
	/* copy dept's mnemonics to pItemSales*/
	_tcsncpy(ParaPlu->auchPluName, ParaDept->auchMnemonic, OP_DEPT_NAME_SIZE);
	memset(ParaPlu->auchAltPluName, 0, sizeof(ParaPlu->auchAltPluName));

	// PLU is to be populated with Departmental data. Continue doing so.
	ParaPlu->uchPrintPriority = ParaDept->uchPrintPriority;
	ParaPlu->ContPlu.usBonusIndex = ParaDept->usBonusIndex;
	ParaPlu->usTareInformation = ParaDept->usTareInformation;  // see also PLU_REQ_TARE mask

	/*
		set building report code, V1.0.04
		set building group number, V2.0.4 for Compass dynamic PLU screens
	 */
	ParaPlu->ContPlu.uchRept = PLU_STANDARD_RPT_CODE;
	ParaPlu->uchGroupNumber = PLU_STANDARD_GROUP_NO;
	ParaPlu->uchColorPaletteCode = PLU_STANDARD_COLOR;

	// Department data extensions for the future.
//	ParaPlu->uchColorPaletteCode = ParaDept->uchColorPaletteCode;
//	ParaPlu->uchRestrict = ParaDept->uchRestrict;
//	ParaPlu->uchTableNumber = ParaDept->uchTableNumber;
//	ParaPlu->uchGroupNumber = ParaDept->uchGroupNumber;
//	ParaPlu->uchPriceMulWeight = ParaDept->uchPriceMulWeight;
//	ParaPlu->ContPlu.uchRept = ParaDept->uchRept;

	return iRet;
}

int  RflPluDataToItemSales(ITEMSALES* pItemSales, CONST OPPLU_PARAENTRY* ParaPlu)
{
	int iRet = 0;  // indicate we have changed the PLU data.

	/* move dept No. into pItemSales->uchDeptNo */
	pItemSales->usDeptNo = ParaPlu->ContPlu.usDept;

	_tcsncpy(pItemSales->aszMnemonic, ParaPlu->auchPluName, STD_PLU_MNEMONIC_LEN);
	_tcsncpy(pItemSales->aszMnemonicAlt, ParaPlu->auchAltPluName, STD_PLU_MNEMONIC_LEN);

	pItemSales->ControlCode.uchItemType = ParaPlu->ContPlu.uchItemType;  /* set PLU type */
	pItemSales->ControlCode.usBonusIndex = ParaPlu->ContPlu.usBonusIndex;
	pItemSales->ControlCode.uchPPICode = ParaPlu->uchLinkPPI;
	pItemSales->ControlCode.uchReportCode = ParaPlu->ContPlu.uchRept;

	/* Print Priority, R3.0 */
	pItemSales->uchPrintPriority = ParaPlu->uchPrintPriority;
	pItemSales->uchColorPaletteCode = ParaPlu->uchColorPaletteCode;
	pItemSales->usTareInformation = ParaPlu->usTareInformation;

	pItemSales->usLinkNo = ParaPlu->usLinkNo;
	pItemSales->usFamilyCode = ParaPlu->usFamilyCode;
	pItemSales->uchGroupNumber = ParaPlu->uchGroupNumber;
	pItemSales->uchTableNumber = ParaPlu->uchTableNumber;

	/* price multiple, 2172 */
	pItemSales->uchPM = ParaPlu->uchPriceMulWeight;

	RflPluStatusToItemSalesStatus(pItemSales->ControlCode.auchPluStatus, ParaPlu->ContPlu.auchContOther);

	return iRet;
}

int  RflDeptDataToItemSales(ITEMSALES* pItemSales, CONST OPDEPT_PARAENTRY* ParaDept)
{
	int iRet = 0;  // indicate we have changed the PLU data.

	RflDeptStatusToItemSalesStatus(pItemSales->ControlCode.auchPluStatus, ParaDept->auchControlCode);

	_tcsncpy(pItemSales->aszMnemonic, ParaDept->auchMnemonic, OP_DEPT_NAME_SIZE);
	memset(pItemSales->aszMnemonicAlt, 0, sizeof(pItemSales->aszMnemonicAlt));
	pItemSales->usTareInformation = ParaDept->usTareInformation;

	/* Print Priority, R3.0 */
	pItemSales->uchPrintPriority = ParaDept->uchPrintPriority;
	pItemSales->ControlCode.usBonusIndex = ParaDept->usBonusIndex;

	/*
		set building group number, V2.0.4 for Compass dynamic PLU screens
	 */
	pItemSales->ControlCode.uchReportCode = PLU_STANDARD_RPT_CODE;
	pItemSales->uchGroupNumber = PLU_STANDARD_GROUP_NO;
	pItemSales->uchColorPaletteCode = PLU_STANDARD_COLOR;

	// Department data extensions for the future.
//	_tcsncpy(pItemSales->aszMnemonicAlt, ParaDept->auchAltDeptName, OP_DEPT_NAME_SIZE);
//	pItemSales->uchColorPaletteCode = ParaDept->uchColorPaletteCode;
//	pItemSales->uchTableNumber = ParaDept->uchTableNumber;
//	pItemSales->uchGroupNumber = ParaDept->uchGroupNumber;
//	pItemSales->ControlCode.uchReportCode = ParaDept->uchRept;
//	pItemSales->uchPM = ParaDept->uchPriceMulWeight;

	return iRet;
}

/*
 * RflAdjFromPluStatus() create from the PLU Adjective settings
 * the following values:
 *   - uchGroupNo, the Adjective Group Number
 *   - ucImpldVariationNo, the Implied Adjective Variation Number
 *   - uchAdjective, the Adjective Number the combines both in a single value
 * 
 * This function can be used with two different structs because the layout of
 * the first four status array elements are the same for ITEMSALES and a PLU
 * record:
 *   - ITEMSALES  ControlCode.auchPluStatus[]
 *   - OPPLU_PARAENTRY   ContPlu.auchContOther[]
 * 
 * However you can use this function with an OPDEPT_PARAENTRY with the following:
 *     RflAdjFromPluStatus((UCHAR [6]) {[3]=ParaDept->auchControlCode[3])
 * 
 * WARNING: This function can not be used with Department data
 *          because Department data does not have the Implied Adjective
 *          data in the same array entry as does ITEMSALES and
 *          OPPLU_PARAENTRY.
 * 
 * NOTE: The Adjective Number and the Implied Adjective Variation returned
 *       will be zero (0) if there is no Implied Adjective Variation set
 *       in the PLU record. An Implied Adjective Variation of zero indicates
 *       the Adjective key is Compulsory and required when ringing up the PLU.
*/
RflAdjValue RflAdjFromPluStatus(CONST UCHAR *auchPluStatus)
{
	RflAdjValue x = {
		.uchGroupNo = 0,
		.ucImpldVariationNo = (auchPluStatus[4] & PLU_IMP_ADJKEY_MASK),
		.uchAdjective = 0
	};

	/*----- get assumed group number -----*/
	switch (auchPluStatus[3] & PLU_USE_ADJG_MASK) {
	case PLU_USE_ADJG4: x.uchGroupNo++;
	case PLU_USE_ADJG3: x.uchGroupNo++;
	case PLU_USE_ADJG2: x.uchGroupNo++;
	case PLU_USE_ADJG1: x.uchGroupNo++;
		break;
	}

	if (x.uchGroupNo) {
		// If compulsory adjective then we return the start of the range
		// for this group to allow the caller to just add the variation (range 1 thru 5).
		x.uchAdjective = (x.uchGroupNo - 1) * ADJ_VAL_MAX;
		// if not in range of 1 thru ADJ_VAL_MAX then add zero else add the Adjective Variation.
		x.uchAdjective += (x.ucImpldVariationNo * (x.ucImpldVariationNo <= ADJ_VAL_MAX));
	}

	return x;
}


/*
*===========================================================================
** Format   : BOOL RflGetStorageItemLen( UCHAR *puchItem )
*
*    Input  : UCHAR *puchItem - address of item data to determine
*   Output  : none
*    InOut  : none
** Return   : TRUE  -   item is sales item with item discount
*             FALSE -   item is not sales item with item discount
*
** Synopsis : 
*		We calculate the various sizes of pieces of information in the item data we have just
*		read in.  The item data is composed of two parts, an uncompressed header and other information
*		part and a compressed part containing the condiment information along with other transaction
*		information such as quantity.
*
*		The first UCHAR in the buffer is the unzipped size of noncompressed information
*		The first USHORT in the next block is the size of the compressed information
*		The total item size is size of noncompressed information and size of compressed information.
*===========================================================================
*/
USHORT RflGetStorageItemLen (VOID *pSource, ULONG ulActualBytes)
{
    USHORT       usCmpLen;     /* compressed data length */
    UCHAR       *puchRead = pSource;     /* current read point */

	if (ulActualBytes < 2)
		return 0xFFFF;

	if (ulActualBytes < puchRead [0])
		return 0xFFFF;

    usCmpLen =  *( (USHORT *)( &puchRead[puchRead [0]] ) );

    return( puchRead [0] + usCmpLen );               /* return read length */
}

#if 0

// pif.h  near PIF_ERROR_COM_POWER_FAILURE

#define PIF_ERROR_FILE_LESS_RQT        (-10)    // number of bytes read or written is less than requested.
#define PIF_ERROR_FILE_SEEK_FAIL       (-11)    // PifSeek() failed.


/**Synopsis:   SHORT RflReadFileFH(ULONG offulSeekPos, VOID* pReadBuffer, ULONG ulReadSize, SHORT hsFileHandle)
*
* Input :  ULONG     offulSeekPos   Seek value from file head
*          ULONG     ulReadSize     Read buffer size
*          SHORT     hsFileHandle   File handle of file to be read data
*
* Output : VOID * pReadBuffer - Read buffer
*          ULONG * pulActualBytesRead - number of bytes actually read.
*
*InOut :   Nothing
*
**Return : SUCCESS - successful seek and read operation
*          PIF_ERROR_SYSTEM - file handle error or
*          PIF_ERROR_FILE_EOF - offset is past end of file
*          PIF_ERROR_FILE_DISK_FULL - disk is full, no space
*
** Description : Read data from target file.This is a generic function
*                to replace the usage of the following functions that
*                in most respects are duplicates of each other:
*                  - Gcf_ReadFileFH()
*                  - TtlReadFileFH()
*                  - SstReadFileFH()
*                  - TrnReadFile()
*
*                 See as well the following specialized functions:
*                  - EJ_ReadFileA()
*= ======================================================================== =
*/
#if defined(RflReadFileFH)
#pragma message("RflReadFileFH defined")
SPIFRSLT RflReadFileFH_Special(ULONG ulOffset, VOID* pData, ULONG ulSize, PifFileHandle hsFileHandle, ULONG* pulActualBytesRead);

SPIFRSLT RflReadFileFH_Debug(ULONG ulOffset, VOID* pData, ULONG ulSize, PifFileHandle hsFileHandle,
	ULONG* pulActualBytesRead, CONST char* aszFilePath, int nLineNo)
{
	SPIFRSLT  sReturn;

	sReturn = RflReadFileFH_Special(ulOffset, pData, ulSize, hsFileHandle, pulActualBytesRead);
	if (sReturn != SUCCESS) {
		int iLen = 0;
		char  xBuffer[256];

		iLen = strlen(aszFilePath);
		if (iLen > 30) {
			iLen = iLen - 30;
		}
		else {
			iLen = 0;
		}

		sprintf(xBuffer, "RflReadFileFH_Debug(): Error = %d, File %s, lineno = %d", sReturn, aszFilePath + iLen, nLineNo);
		NHPOS_ASSERT_TEXT(0, xBuffer);
	}

	return sReturn;
}

SPIFRSLT RflReadFileFH_Special(ULONG ulOffset, VOID* pData, ULONG ulSize, PifFileHandle hsFileHandle, ULONG* pulActualBytesRead)
#else
SPIFRSLT RflReadFileFH(ULONG offulSeekPos, VOID* pReadBuffer, ULONG ulReadSize, PifFileHandle hsFileHandle, ULONG* pulActualBytesRead)
#endif
{
	ULONG     ulActualPosition;
	ULONG	  ulActualBytesRead; //RPH 11-7-3
	SPIFRSLT  sCallStat = 0;

	if (pulActualBytesRead == NULL) pulActualBytesRead = &ulActualBytesRead;

	*pulActualBytesRead = 0;

	if (hsFileHandle < 0) {
		char xBuff[64];
		sprintf(xBuff, "==ERROR: RflReadFileFH() hsFileHandle = %d", hsFileHandle);
		NHPOS_ASSERT_TEXT(hsFileHandle >= 0, xBuff);
		// No return here. Let PifSeekFile() abort.
	}

	sCallStat = PifSeekFile(hsFileHandle, offulSeekPos, &ulActualPosition);
	if (sCallStat < 0) {
		char xBuff[64];
		sprintf(xBuff, "==ERROR: RflReadFileFH() PifSeekFile() = %d", sCallStat);
		NHPOS_ASSERT_TEXT(sCallStat >= 0, xBuff);
		return sCallStat;
	}

	// allow this function to set the read pointer position regardless
	// of whether the number of bytes to read or invalid buffer address.
	if (ulReadSize == 0 || pReadBuffer == NULL) {
		return SUCCESS;
	}

	//RPH 11-7-3 Changes for PifReadFile
	sCallStat = PifReadFile(hsFileHandle, pReadBuffer, ulReadSize, pulActualBytesRead);
	if (sCallStat < 0) {
		char xBuff[64];
		sprintf(xBuff, "==ERROR: RflReadFileFH() PifReadFile() = %d", sCallStat);
		NHPOS_ASSERT_TEXT(sCallStat >= 0, xBuff);
		return sCallStat;
	}

	if (*pulActualBytesRead != ulReadSize) {
		return PIF_ERROR_FILE_LESS_RQT;
	}

	return SUCCESS;
}

/*
*==========================================================================
**    Synopsis:   SHORT RflWriteFileFH(ULONG  offulSeekPos,
*                                     VOID   *pWriteBuffer,
*                                     ULONG  ulWriteSize,
*                                     SHORT  hsFileHandle)
*
*       Input:    ULONG     offulSeekPos   Seek value from file head for writing.
*                 VOID      *pWriteBuffer  Write buffer
*                 ULONG     ulWriteSize    Write buffer size
*                 SHORT     hsFileHandle   File handle of file to be written data
*
*      Output:    Nothing
*       InOut:
*
**Return : SUCCESS - successful seek and read operation
*          PIF_ERROR_SYSTEM - file handle error or
*          PIF_ERROR_FILE_EOF - offset is past end of file
*          PIF_ERROR_FILE_DISK_FULL - disk is full, no space
*
**  Description:  Write data from target file. This is a generic function
*                 to replace the usage of the following functions that
*                 in most respects are duplicates of each other:
*                   - Gcf_WriteFileFH()
*                   - SstWriteFileFH()
*                   - TrnWriteFile()
*
*                 See as well the following specialized functions:
*                   - EJ_WriteFile()
*==========================================================================
*/
#if defined(RflWriteFileFH)
#pragma message("RflWriteFileFH defined")
SPIFRSLT RflWriteFileFH_Special(ULONG ulOffset, const VOID* pData, ULONG ulSize, PifFileHandle hsFileHandle);

SPIFRSLT RflWriteFileFH_Debug(ULONG ulOffset, const VOID* pData, ULONG ulSize, PifFileHandle hsFileHandle,
	CONST char* aszFilePath, int nLineNo)
{
	SPIFRSLT   sReturn;

	sReturn = RflWriteFileFH_Special(ulOffset, pData, ulSize, hsFileHandle);
	if (sReturn != SUCCESS) {
		int iLen = 0;
		char  xBuffer[256];

		iLen = strlen(aszFilePath);
		if (iLen > 30) {
			iLen = iLen - 30;
		}
		else {
			iLen = 0;
		}

		sprintf(xBuffer, "RflWriteFileFH_Debug(): Error = %d, File %s, lineno = %d", sReturn, aszFilePath + iLen, nLineNo);
		NHPOS_ASSERT_TEXT(0, xBuffer);
	}

	return sReturn;
}

SPIFRSLT RflWriteFileFH_Special(ULONG ulOffset, const VOID* pData, ULONG ulSize, PifFileHandle hsFileHandle)
#else
SPIFRSLT RflWriteFileFH(ULONG offulSeekPos, VOID* pWriteBuffer, ULONG ulWriteSize, PifFileHandle  hsFileHandle)
#endif
{
	ULONG     ulActualPosition;           /* for seek */
	SPIFRSLT  sCallStat = 0;

	if (hsFileHandle < 0) {
		char xBuff[64];
		sprintf(xBuff, "==ERROR: RflWriteFileFH() hsFileHandle = %d", hsFileHandle);
		NHPOS_ASSERT_TEXT(hsFileHandle >= 0, xBuff);
		// No return here. Let PifSeekFile() abort.
	}

	sCallStat = PifSeekFile(hsFileHandle, offulSeekPos, &ulActualPosition);
	if (sCallStat < 0) {
		char xBuff[64];
		sprintf(xBuff, "==ERROR: RflWriteFileFH() PifSeekFile() = %d", sCallStat);
		NHPOS_ASSERT_TEXT(sCallStat >= 0, xBuff);
		return sCallStat;
	}

	// allow this function to set the read pointer position regardless
	// of whether the number of bytes to read or invalid buffer address.
	if (ulWriteSize == 0 || pWriteBuffer == NULL) {
		return SUCCESS;
	}

	sCallStat = PifWriteFile(hsFileHandle, pWriteBuffer, ulWriteSize);
	if (sCallStat < 0) {
		char xBuff[64];
		sprintf(xBuff, "==ERROR: RflWriteFileFH() PifWriteFile() = %d", sCallStat);
		NHPOS_ASSERT_TEXT(sCallStat >= 0, xBuff);
		return sCallStat;
	}

	return SUCCESS;
}
#endif

/****** End of Source ******/
