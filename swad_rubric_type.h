// swad_rubric_type.h: definition of types for rubrics

#ifndef _SWAD_RUB_TYP
#define _SWAD_RUB_TYP
/*
    SWAD (Shared Workspace At a Distance),
    is a web platform developed at the University of Granada (Spain),
    and used to support university teaching.

    This file is part of SWAD core.
    Copyright (C) 1999-2026 Antonio Cañas Vargas

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU Affero General 3 License as
    published by the Free Software Foundation, either version 3 of the
    License, or (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU Affero General Public License for more details.

    You should have received a copy of the GNU Affero General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
/*****************************************************************************/
/********************************* Headers ***********************************/
/*****************************************************************************/

#include "swad_date.h"
#include "swad_hierarchy_type.h"
#include "swad_program_resource.h"
#include "swad_string.h"

/*****************************************************************************/
/************************** Public types and constants ***********************/
/*****************************************************************************/

#define Rub_MAX_CHARS_TITLE	(128 - 1)	// 127
#define Rub_MAX_BYTES_TITLE	((Rub_MAX_CHARS_TITLE + 1) * Cns_MAX_BYTES_PER_CHAR - 1)	// 2047

#define RubCri_MAX_CHARS_TITLE	(256 - 1)	// 255
#define RubCri_MAX_BYTES_TITLE	((RubCri_MAX_CHARS_TITLE + 1) * Cns_MAX_BYTES_PER_CHAR - 1)	// 4095

#define Rub_SCORE_STEP	 0.01

#define Rub_NUM_VALUES 2
typedef enum
  {
   Rub_MIN = 0,
   Rub_MAX = 1,
  } Rub_ValueRange_t;

struct Rub_Rubric
  {
   long RubCod;				// Rubric code
   long HieCod;				// Course code
   long UsrCod;				// Author code
   unsigned RubInd;			// Rubric index (position)
   double Values[Rub_NUM_VALUES];	// Minimum and maximum
   double Score;			// Score value (limited between minimum and maximum)
   char Title[Rub_MAX_BYTES_TITLE + 1];	// Title
   char *Txt;				// Text (dynamically allocated)
  };

struct RubCri_Criterion
  {
   long RubCod;				// Rubric code
   long CriCod;				// Criterion code
   unsigned CriInd;			// Criterion index (position in the rubric)
   struct Rsc_Link Link;
   double Values[Rub_NUM_VALUES];	// Minimum and maximum
   double Weight;			// Relative weight (from 0.0 to 1.0)
   char Title[RubCri_MAX_BYTES_TITLE + 1];	// Title of the criterion
  };

struct Rub_Rubrics
  {
   Cac_Status_t LstReadStatus;		// Is the list already read from database...
					// ...or it needs to be read?
   unsigned Num;			// Total number of rubrics
   long *Lst;				// List of rubric codes
   unsigned ThisPage;
   long RubCod;				// Selected/current rubric code
   unsigned RubInd;			// Current rubric index
   unsigned MaxRubInd;			// Maximum rubric index in this course
   struct RubCri_Criterion Criterion;	// Selected/current criterion
  };

/* Stack node to check is a rubric is recursive */
struct Rub_Node
  {
   long RubCod;
   struct Rub_Node *Prev;
  };

struct Rub_ListRubCods
  {
   long *RubCods;
   unsigned NumRubs;
  };

/***** Display setting in rubric-based grading? *****/
#define Rub_NUM_DISPLAY 3
typedef enum
  {
   Rub_UNKNOWN,
   Rub_DONT_DISPLAY,
   Rub_DISPLAY,
  } Rub_Display_t;
#define Rub_DISPLAY_DEFAULT Rub_DISPLAY

struct Rub_Settings
  {
   Pho_DisplayPhotos_t DisplayPhotos;
   Rub_Display_t DisplayLimCrit;
   Rub_Display_t DisplayWeights;
  };

#endif
