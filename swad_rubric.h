// swad_rubric.h: assessment rubrics

#ifndef _SWAD_RUB
#define _SWAD_RUB
/*
    SWAD (Shared Workspace At a Distance in Spanish),
    is a web platform developed at the University of Granada (Spain),
    and used to support university teaching.

    This file is part of SWAD core.
    Copyright (C) 1999-2026 Antonio Cañas Vargas

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU Affero General Public License as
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

#include "swad_project.h"
#include "swad_rubric_type.h"
#include "swad_string.h"

/*****************************************************************************/
/************************** Public types and constants ***********************/
/*****************************************************************************/

#define Rub_AFTER_LAST_RUBRIC		((unsigned)((1UL << 31) - 1))	// 2^31 - 1, don't change this number because it is used in database
#define RubCri_AFTER_LAST_CRITERION	((unsigned)((1UL << 31) - 1))	// 2^31 - 1, don't change this number because it is used in database

#define Rub_NUM_CHECK_RUB_COD 2
typedef enum
  {
   Rub_DONT_CHECK_RUB_COD = 0,
   Rub_CHECK_RUB_COD      = 1,
  } Rub_CheckRubCod_t;

/*****************************************************************************/
/***************************** Public prototypes *****************************/
/*****************************************************************************/

void Rub_ResetRubrics (struct Rub_Rubrics *Rubrics);
void Rub_RubricConstructor (struct Rub_Rubric *Rubric);
void Rub_RubricDestructor (struct Rub_Rubric *Rubric);

void Rub_SeeAllRubricsStd (void);
void Rub_SeeAllRubricsTch (void);
void Rub_ListAllRubrics (struct Rub_Rubrics *Rubrics,Act_Action_t NextAction);
Usr_Can_t Rub_CheckIfICanEditRubrics (void);
Usr_Can_t Rub_CheckIfICanEdit (void);
void Rub_SeeOneRubricStd (void);
void Rub_SeeOneRubricTch (void);
void Rub_ShowOnlyOneRubric (struct Rub_Rubrics *Rubrics,
			    struct Rub_Rubric *Rubric,
			    Act_Action_t NextAction);

void Rub_SetCurrentRubCod (long GamCod);
void Rub_PutPars (const void *Rubrics);
void Rub_GetPars (struct Rub_Rubrics *Rubrics,struct Rub_Rubric *Rubric,
		  Rub_CheckRubCod_t CheckRubCod);

void Rub_GetListRubrics (struct Rub_Rubrics *Rubrics);
void Rub_GetRubricDataByCod (struct Rub_Rubric *Rubric);
void Rub_FreeListRubrics (struct Rub_Rubrics *Rubrics);

void Rub_ReqRemRubric (void);
void Rub_RemoveRubric (void);
void Rub_MoveUpRubric (void);
void Rub_MoveDownRubric (void);
void Rub_RemoveCrsRubrics (long HieCod);

void Rub_ReqCreatOrEditRubric (void);
void Rub_PutFormsOneRubric (struct Rub_Rubrics *Rubrics,
			    struct Rub_Rubric *Rubric,
			    const struct RubCri_Criterion *LastEditedCriterion,
			    OldNew_OldNew_t OldNewRubric);

void Rub_ReceiveRubric (void);

void Rub_PushRubCod (struct Rub_Node **TOS,long RubCod);
void Rub_PopRubCod (struct Rub_Node **TOS);
Exi_Exist_t Rub_FindRubCodInStack (const struct Rub_Node *TOS,long RubCod);

//-------------------------- Listing users rubrics -----------------------------
void Rub_SelectUsrsToSeeGrades (void);

void Rub_SeeRubricBasedGradesInPrj (void);
void Rub_SeeUsrsRubricBasedGrades (void);
void Rub_PrnUsrsRubricBasedGrades (void);

void Rub_SeeMyRubricBasedGrades (void);
void Rub_PrnMyRubricBasedGrades (void);

void Rub_GetListMyRubCods (const struct Rub_Rubrics *Rubrics,
			   struct Rub_ListRubCods *LstRubsSel);
void Rub_PutSelectorMyRubrics (const struct Rub_Rubrics *Rubrics,
			       const struct Rub_ListRubCods *LstRubsSel,
			       Vie_UsrsViewType_t UsrsViewType,
			       Act_Action_t NextAction,
			       void (*FuncPars) (const void *Args),const void *Args);
void Rub_FreeListMyRubCods (struct Rub_ListRubCods *LstRubsSel);

void Rub_GetDisplaySettings (struct Rub_Settings *Settings);
void Rub_PutFormsDisplaySettings (Act_Action_t NextAction,
				  void (*FuncPars) (const void *Args),const void *Args,
				  const struct Rub_Settings *Settings);
void Rub_UsrsRubricBasedGradesTable (struct Rub_Rubrics *Rubrics,
				     struct Rub_ListRubCods *LstRubsSel,
				     Vie_UsrsViewType_t UsrsViewType,
				     Act_Action_t NextAction,
				     void (*FuncPars) (const void *Args),const void *Args,
				     const struct Rub_Settings *Settings,
				     const struct Usr_ListUsrCods *ListCods);
void Rub_MyRubricBasedGradesTable (struct Rub_Rubrics *Rubrics,
				   struct Rub_ListRubCods *LstRubsSel,
				   Vie_UsrsViewType_t UsrsViewType,
				   const struct Rub_Settings *Settings);

//-------------------------------- Figures ------------------------------------
void Rub_GetAndShowRubricsStats (Hie_Level_t HieLvl);

#endif
