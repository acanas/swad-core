// swad_rubric_criteria.c: criteria in assessment rubrics
/*
    SWAD (Shared Workspace At a Distance),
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

#include <float.h>		// For DBL_MAX
#include <mysql/mysql.h>	// To access MySQL databases
#include <stdlib.h>		// For free
#include <string.h>		// For string functions

#include "swad_action_list.h"
#include "swad_alert.h"
#include "swad_assignment_resource.h"
#include "swad_box.h"
#include "swad_browser.h"
#include "swad_database.h"
#include "swad_error.h"
#include "swad_exam_resource.h"
#include "swad_exam_result.h"
#include "swad_form.h"
#include "swad_game_resource.h"
#include "swad_global.h"
#include "swad_match_result.h"
#include "swad_parameter.h"
#include "swad_parameter_code.h"
#include "swad_project_database.h"
#include "swad_resource.h"
#include "swad_resource_database.h"
#include "swad_rubric.h"
#include "swad_rubric_criteria.h"
#include "swad_rubric_database.h"

/*****************************************************************************/
/************** External global variables from others modules ****************/
/*****************************************************************************/

extern struct Globals Gbl;

/*****************************************************************************/
/***************************** Private constants *****************************/
/*****************************************************************************/

#define RubCri_WEIGHT_MIN	-1.0
#define RubCri_WEIGHT_MAX	 1.0
#define RubCri_WEIGHT_STEP	 0.000001

/*****************************************************************************/
/***************************** Private prototypes ****************************/
/*****************************************************************************/

static void RubCri_PutParsOneCriterion (const void *Rubrics);

static void RubCri_PutFormNewCriterion (struct Rub_Rubrics *Rubrics,
				        unsigned MaxCriInd,
				        const struct RubCri_Criterion *LastEditedCriterion);
static void RubCri_ReceiveCriterionFieldsFromForm (struct RubCri_Criterion *Criterion);
static Err_SuccessOrError_t RubCri_CheckCriterionTitleReceivedFromForm (const struct RubCri_Criterion *Criterion,
                                     					const char NewTitle[RubCri_MAX_BYTES_TITLE + 1]);

static void RubCri_ChangeValueCriterion (Rub_ValueRange_t ValueRange);

static void RubCri_CreateCriterion (struct RubCri_Criterion *Criterion);

static void RubCri_ListOneOrMoreCriteriaForSeeing (unsigned NumCriteria,
                                                   MYSQL_RES *mysql_res);
static void RubCri_ListOneOrMoreCriteriaForEdition (struct Rub_Rubrics *Rubrics,
						    const struct Rub_Rubric *Rubric,
					            unsigned MaxCriInd,
					            unsigned NumCriteria,
                                                    MYSQL_RES *mysql_res);
static void RubCri_WriteIndex (const struct RubCri_Criterion *Criterion);
static void RubCri_WriteTitle (const struct RubCri_Criterion *Criterion);
static void RubCri_WriteLink (const struct RubCri_Criterion *Criterion);
static bool RubCri_CheckIfLinkIsValid (const struct Rsc_Link *Link);
static void RubCri_ShowClipboardToChangeLink (const struct Rsc_Link *CurrentLink,
					      HTM_Attributes_t Attributes);
static bool RubCri_CheckIfLinkIsValid (const struct Rsc_Link *Link);
static void RubCri_WriteMinimumMaximum (const struct RubCri_Criterion *Criterion);
static void RubCri_WriteWeight (const struct RubCri_Criterion *Criterion);
static void RubCri_WriteTotalLabel (unsigned ColSpan);
static void RubCri_WriteTotalValue (double Total);

static void RubCri_ChangeCriterionScore (void);

static void RubCri_PutTableHeadingForSeeing (void);
static void RubCri_PutTableHeadingForEdition (void);

static void RubCri_GetAndCheckRubricAndCriterion (struct Rub_Rubrics *Rubrics,
						  struct Rub_Rubric *Rubric,
						  struct RubCri_Criterion *Criterion);

static void RubCri_ExchangeCriteria (long RubCod,
                                     unsigned CriIndTop,unsigned CriIndBottom);

/*****************************************************************************/
/*************** Put parameter to edit one rubric criterion ******************/
/*****************************************************************************/

static void RubCri_PutParsOneCriterion (const void *Rubrics)
  {
   if (Rubrics)
     {
      Rub_PutPars (Rubrics);
      ParCod_PutPar (ParCod_Cri,((struct Rub_Rubrics *) Rubrics)->CriCod);
     }
  }

/*****************************************************************************/
/******************** Get criterion data using its code **********************/
/*****************************************************************************/

void RubCri_GetCriterionDataByCod (struct RubCri_Criterion *Criterion)
  {
   MYSQL_RES *mysql_res;

   /***** Trivial check *****/
   if (Criterion->CriCod <= 0)
     {
      /* Initialize to empty criterion */
      RubCri_ResetCriterion (Criterion);
      return;
     }

   /***** Get data of rubric criterion from database *****/
   switch (Rub_DB_GetCriterionDataByCod (&mysql_res,Criterion->CriCod))
     {
      case Exi_EXISTS:
	 RubCri_GetCriterionDataFromRow (mysql_res,Criterion);
	 break;
      case Exi_DOES_NOT_EXIST:
      default:
	 /* Initialize to empty criterion */
	 RubCri_ResetCriterion (Criterion);
	 break;
     }

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/*************** Put a form to create/edit a rubric criterion ****************/
/*****************************************************************************/
// The new criterion is filled with the values of the last edited criterion

static void RubCri_PutFormNewCriterion (struct Rub_Rubrics *Rubrics,
				        unsigned MaxCriInd,
				        const struct RubCri_Criterion *LastEditedCriterion)
  {
   extern const char *Rub_ParValues[Rub_NUM_VALUES];
   struct RubCri_Criterion Criterion;
   Rub_ValueRange_t ValueRange;

   /***** Reset criterion *****/
   RubCri_ResetCriterion (&Criterion);

   /***** Begin form to create *****/
   Frm_BeginFormTable (ActNewCri,NULL,Rub_PutPars,Rubrics,"TBL_SCROLL");

      /***** Table heading *****/
      RubCri_PutTableHeadingForEdition ();

      /***** Begin row *****/
      HTM_TR_Begin (NULL);

	 /***** Icons *****/
	 HTM_TD_Begin ("class=\"BT\"");
	 HTM_TD_End ();

	 /***** Index *****/
	 HTM_TD_Begin ("class=\"RT\"");
	    Lay_WriteIndex (MaxCriInd + 1,"DAT");
	 HTM_TD_End ();

	 /***** Title *****/
	 HTM_TD_Begin ("class=\"LT\"");
	    HTM_INPUT_TEXT ("Title",RubCri_MAX_CHARS_TITLE,LastEditedCriterion->Title,
			    HTM_REQUIRED,
			    "id=\"Title\" class=\"INPUT_FULL_NAME INPUT_%s\"",
			    The_GetSuffix ());
	 HTM_TD_End ();

	 /***** Link *****/
	 HTM_TD_Begin ("class=\"LT\"");
	    RubCri_ShowClipboardToChangeLink (NULL,HTM_NO_ATTR);
	 HTM_TD_End ();

	 /***** Minimum and maximum values of the criterion *****/
	 for (ValueRange  = (Rub_ValueRange_t) 0;
	      ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	      ValueRange++)
	   {
	    HTM_TD_Begin ("class=\"RT\"");
	       HTM_INPUT_FLOAT (Rub_ParValues[ValueRange],
				-DBL_MAX,DBL_MAX,Rub_SCORE_STEP,
				LastEditedCriterion->Values[ValueRange],
				HTM_REQUIRED,
				" class=\"INPUT_FLOAT INPUT_%s\"",The_GetSuffix ());
	    HTM_TD_End ();
	   }

	 /***** Weight *****/
	 HTM_TD_Begin ("class=\"RT\"");
	    HTM_INPUT_FLOAT ("Weight",
			     RubCri_WEIGHT_MIN,
			     RubCri_WEIGHT_MAX,
			     RubCri_WEIGHT_STEP,
			     LastEditedCriterion->Weight,
			     HTM_REQUIRED,
			     " class=\"INPUT_FLOAT INPUT_%s\"",The_GetSuffix ());
	 HTM_TD_End ();

      /***** End row *****/
      HTM_TR_End ();

   /***** End form to create *****/
   Frm_EndFormTable (Btn_CREATE);
  }

/*****************************************************************************/
/********** Receive data from form to create a new rubric criterion **********/
/*****************************************************************************/

void RubCri_ReceiveNewCriterion (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);

      /***** Get rubric data from database *****/
      Rub_GetRubricDataByCod (&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** If I can edit rubrics ==> receive criterion from form *****/
      RubCri_ReceiveCriterionFieldsFromForm (&Criterion);
      Criterion.RubCod = Rubric.RubCod;

      if (RubCri_CheckCriterionTitleReceivedFromForm (&Criterion,
						      Criterion.Title) == Err_SUCCESS)
	{
	 RubCri_CreateCriterion (&Criterion);	// Add new criterion to database
	 Rubrics.CriCod = Criterion.CriCod;
	}

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,&Criterion,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

static void RubCri_ReceiveCriterionFieldsFromForm (struct RubCri_Criterion *Criterion)
  {
   extern const char *Rub_ParValues[Rub_NUM_VALUES];
   Rub_ValueRange_t ValueRange;
   char ValueStr[64];
   char WeightStr[64];

   /***** Get criterion title *****/
   Par_GetParText ("Title",Criterion->Title,RubCri_MAX_BYTES_TITLE);

   /***** Get criterion link to resource *****/
   if (Rsc_GetParLink (&Criterion->Link) == Err_SUCCESS)
      /***** Remove link from clipboard *****/
      Rsc_DB_RemoveLinkFromClipboard (&Criterion->Link);

   /***** Get minimum and maximum values of criterion *****/
   for (ValueRange  = (Rub_ValueRange_t) 0;
	ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	ValueRange++)
     {
      Par_GetParText (Rub_ParValues[ValueRange],ValueStr,sizeof (ValueStr) - 1);
      if (Str_GetDoubleFromStr (ValueStr,
				&Criterion->Values[ValueRange]) == Err_ERROR)
	 Criterion->Values[ValueRange] = 0.0;
     }

   /***** Get criterion weight *****/
   Par_GetParText ("Weight",WeightStr,sizeof (WeightStr) - 1);
   if (Str_GetDoubleFromStr (WeightStr,&Criterion->Weight) == Err_ERROR)
      Criterion->Weight = 0.0;
  }

static Err_SuccessOrError_t RubCri_CheckCriterionTitleReceivedFromForm (const struct RubCri_Criterion *Criterion,
                                     					const char NewTitle[RubCri_MAX_BYTES_TITLE + 1])
  {
   extern const char *Txt_Already_existed_a_criterion_in_this_rubric_with_the_title_X;
   Err_SuccessOrError_t SuccessOrError = Err_SUCCESS;

   /***** Check if title is correct *****/
   if (NewTitle[0])	// If there's an criterion title
     {
      /* If title of criterion was in database... */
      if (Rub_DB_CheckIfSimilarCriterionExists (Criterion,NewTitle) == Exi_EXISTS)
	{
	 SuccessOrError = Err_ERROR;
	 Ale_ShowAlert (Ale_WARNING,
			Txt_Already_existed_a_criterion_in_this_rubric_with_the_title_X,
			Criterion->Title);
	}
     }
   else	// If there is not a criterion title
     {
      SuccessOrError = Err_ERROR;
      Ale_CreateAlertYouMustSpecifyTheTitle ();
     }

   return SuccessOrError;
  }

/*****************************************************************************/
/************* Receive form to change title of rubric criterion **************/
/*****************************************************************************/

void RubCri_ChangeTitle (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;
   char NewTitle[RubCri_MAX_BYTES_TITLE + 1];

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric,&Criterion);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	Err_NoPermissionExit ();

      /***** Receive new title from form *****/
      Par_GetParText ("Title",NewTitle,RubCri_MAX_BYTES_TITLE);

      /***** Check if title should be changed *****/
      if (RubCri_CheckCriterionTitleReceivedFromForm (&Criterion,
						      NewTitle) == Err_SUCCESS)
	{
	 /* Update title and database table */
	 Str_Copy (Criterion.Title,NewTitle,sizeof (Criterion.Title) - 1);
	 Rub_DB_UpdateCriterionTitle (&Criterion);
	}

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,&Criterion,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/********* Receive form to change minimum/maximum value of criterion *********/
/*****************************************************************************/

void RubCri_ChangeMinValue (void)
  {
   RubCri_ChangeValueCriterion (Rub_MIN);
  }

void RubCri_ChangeMaxValue (void)
  {
   RubCri_ChangeValueCriterion (Rub_MAX);
  }

static void RubCri_ChangeValueCriterion (Rub_ValueRange_t ValueRange)
  {
   extern const char *Rub_ParValues[Rub_NUM_VALUES];
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;
   char ValueStr[64];

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);
      // Rubrics.Criterion.RubCod = Rubric.RubCod;
      Criterion.CriCod = ParCod_GetAndCheckPar (ParCod_Cri);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric,&Criterion);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Receive new value from form *****/
      Par_GetParText (Rub_ParValues[ValueRange],ValueStr,sizeof (ValueStr) - 1);
      if (Str_GetDoubleFromStr (ValueStr,
				&Criterion.Values[ValueRange]) == Err_ERROR)
	 Criterion.Values[ValueRange] = 0.0;

      /***** Change value *****/
      /* Update the table changing old value by new value */
      Rub_DB_UpdateCriterionValue (&Criterion,ValueRange);

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,&Criterion,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/****************** Receive form to change criterion weight ******************/
/*****************************************************************************/

void RubCri_ChangeWeight (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;
   char WeightStr[64];

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);
      Criterion.RubCod = Rubric.RubCod;
      Criterion.CriCod = ParCod_GetAndCheckPar (ParCod_Cri);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric,&Criterion);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Receive new weight from form *****/
      Par_GetParText ("Weight",WeightStr,sizeof (WeightStr) - 1);
      if (Str_GetDoubleFromStr (WeightStr,&Criterion.Weight) == Err_ERROR)
	 Criterion.Weight = 0.0;

      /***** Change value *****/
      /* Update the table changing old weight by new weight */
      Rub_DB_UpdateCriterionWeight (&Criterion);

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,&Criterion,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/************************ Create a new rubric criterion **********************/
/*****************************************************************************/

static void RubCri_CreateCriterion (struct RubCri_Criterion *Criterion)
  {
   unsigned MaxCriInd;

   /***** Get maximum criterion index *****/
   MaxCriInd = Rub_DB_GetMaxCriterionIndexInRubric (Criterion->RubCod);

   /***** Create a new criterion *****/
   Criterion->CriInd = MaxCriInd + 1;
   Criterion->CriCod = Rub_DB_CreateCriterion (Criterion);
  }

/*****************************************************************************/
/***************** List the criteria of a rubric for seeing ******************/
/*****************************************************************************/

void RubCri_ListCriteriaForSeeing (long RubCod)
  {
   extern const char *Hlp_ASSESSMENT_Rubrics_criteria;
   extern const char *Txt_Assessment_criteria;
   MYSQL_RES *mysql_res;
   unsigned NumCriteria;

   /***** Get data of rubric criteria from database *****/
   NumCriteria = Rub_DB_GetCriteria (&mysql_res,RubCod);

   /***** Begin box *****/
   Box_BoxBegin (Txt_Assessment_criteria,NULL,NULL,
		 Hlp_ASSESSMENT_Rubrics_criteria,Box_NOT_CLOSABLE);

      /***** Show table with rubric criteria *****/
      if (NumCriteria)
         RubCri_ListOneOrMoreCriteriaForSeeing (NumCriteria,mysql_res);

   /***** End box *****/
   Box_BoxEnd ();

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/**************** List the criteria of a rubric for edition ******************/
/*****************************************************************************/

void RubCri_ListCriteriaForEdition (struct Rub_Rubrics *Rubrics,
				    const struct Rub_Rubric *Rubric,
				    const struct RubCri_Criterion *LastEditedCriterion)
  {
   extern const char *Hlp_ASSESSMENT_Rubrics_criteria;
   extern const char *Txt_Assessment_criteria;
   MYSQL_RES *mysql_res;
   unsigned MaxCriInd;
   unsigned NumCriteria;
   Usr_Can_t ICanEditCriteria = Rub_CheckIfICanEdit ();

   /***** Get maximum criterion index *****/
   MaxCriInd = Rub_DB_GetMaxCriterionIndexInRubric (Rubric->RubCod);

   /***** Get data of rubric criteria from database *****/
   NumCriteria = Rub_DB_GetCriteria (&mysql_res,Rubric->RubCod);

   /***** Begin box *****/
   Box_BoxBegin (Txt_Assessment_criteria,NULL,NULL,
		 Hlp_ASSESSMENT_Rubrics_criteria,Box_NOT_CLOSABLE);

      /***** Show table with rubric criteria *****/
      if (NumCriteria)
	 RubCri_ListOneOrMoreCriteriaForEdition (Rubrics,Rubric,
						 MaxCriInd,
						 NumCriteria,mysql_res);

      /***** Put forms to create/edit a criterion *****/
      if (ICanEditCriteria == Usr_CAN)
	 RubCri_PutFormNewCriterion (Rubrics,MaxCriInd,LastEditedCriterion);

   /***** End box *****/
   Box_BoxEnd ();

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/********************** List rubric criteria for edition *********************/
/*****************************************************************************/

static void RubCri_ListOneOrMoreCriteriaForSeeing (unsigned NumCriteria,
                                                   MYSQL_RES *mysql_res)
  {
   unsigned NumCriterion;
   struct RubCri_Criterion Criterion;
   double SumOfWeights = 0.0;

   /***** Begin table *****/
   HTM_TABLE_BeginWideMarginPadding (2);

      /***** Write the heading *****/
      RubCri_PutTableHeadingForSeeing ();

      /***** Write rows *****/
      for (NumCriterion = 0, The_ResetRowColor ();
	   NumCriterion < NumCriteria;
	   NumCriterion++, The_ChangeRowColor ())
	{
	 /***** Reset criterion *****/
	 RubCri_ResetCriterion (&Criterion);

	 /***** Get criterion data *****/
	 RubCri_GetCriterionDataFromRow (mysql_res,&Criterion);
	 SumOfWeights += Criterion.Weight;

	 /***** Begin row *****/
	 HTM_TR_Begin (NULL);

	    /***** Index, title, link, minimum/maximum values
	           and weight of criterion *****/
	    RubCri_WriteIndex (&Criterion);
	    RubCri_WriteTitle (&Criterion);
	    RubCri_WriteLink (&Criterion);
	    RubCri_WriteMinimumMaximum (&Criterion);
	    RubCri_WriteWeight (&Criterion);

	 /***** End row *****/
	 HTM_TR_End ();
	}

      /***** Write total row *****/
      HTM_TR_Begin (NULL);
	 RubCri_WriteTotalLabel (5);
	 RubCri_WriteTotalValue (SumOfWeights);
      HTM_TR_End ();

   /***** End table *****/
   HTM_TABLE_End ();
  }

/*****************************************************************************/
/********************** List rubric criteria for edition *********************/
/*****************************************************************************/

static void RubCri_ListOneOrMoreCriteriaForEdition (struct Rub_Rubrics *Rubrics,
						    const struct Rub_Rubric *Rubric,
					            unsigned MaxCriInd,
					            unsigned NumCriteria,
                                                    MYSQL_RES *mysql_res)
  {
   extern const char *Rub_ParValues[Rub_NUM_VALUES];
   // Actions to change minimum/maximum criterion values
   static Act_Action_t RubCri_ActionsValues[Rub_NUM_VALUES] =
     {
      [Rub_MIN] = ActChgMinCri,
      [Rub_MAX] = ActChgMaxCri,
     };
   unsigned NumCriterion;
   struct RubCri_Criterion Criterion;
   char *Anchor;
   Rub_ValueRange_t ValueRange;
   double SumOfWeights = 0.0;
   long SelectedCriCod = Rubrics->CriCod;
   Lay_Highlight_t HighlightRow;

   /***** Set parameter rubric code *****/
   Rubrics->RubCod = Rubric->RubCod;

   /***** Begin table *****/
   HTM_TABLE_Begin ("TBL_SCROLL");

      /***** Write the heading *****/
      RubCri_PutTableHeadingForEdition ();

      /***** Write rows *****/
      for (NumCriterion = 0, The_ResetRowColor ();
	   NumCriterion < NumCriteria;
	   NumCriterion++, The_ChangeRowColor ())
	{
	 /***** Get criterion data *****/
	 RubCri_GetCriterionDataFromRow (mysql_res,&Criterion);
	 Rubrics->CriCod = Criterion.CriCod;
	 SumOfWeights += Criterion.Weight;
	 HighlightRow = Criterion.CriCod == SelectedCriCod ? Lay_HIGHLIGHT :
							     Lay_DONT_HIGHLIGHT;

	 /***** Build anchor string *****/
	 Frm_SetAnchorStr (Criterion.CriCod,&Anchor);

	 /***** Begin row *****/
	 HTM_TR_Begin ("id=\"%s\" class=\"%s\"",
		       Anchor,The_GetColorRowsHighlight (HighlightRow));

	    /***** Icons *****/
	    HTM_TD_Begin ("class=\"BT\"");

	       /* Put icon to remove the criterion */
	       Ico_PutContextualIconToRemove (ActReqRemCri,NULL,
					      RubCri_PutParsOneCriterion,Rubrics);

	       /* Put icon to move up the criterion */
	       if (Criterion.CriInd > 1)
	          Ico_PutContextualIconToMove (ActUp_Cri,Anchor,
					       RubCri_PutParsOneCriterion,Rubrics,
					       Mov_UP);
	       else
		  Ico_PutIconMoveNotAllowed (Mov_UP);

	       /* Put icon to move down the criterion */
	       if (Criterion.CriInd < MaxCriInd)
		  Ico_PutContextualIconToMove (ActDwnCri,Anchor,
					       RubCri_PutParsOneCriterion,Rubrics,
					       Mov_DOWN);
	       else
		  Ico_PutIconMoveNotAllowed (Mov_DOWN);

	    HTM_TD_End ();

	    /***** Index *****/
	    RubCri_WriteIndex (&Criterion);

	    /***** Title *****/
	    HTM_TD_Begin ("class=\"LT\"");
		  Frm_BeginFormAnchor (ActChgTitCri,Anchor);
		     RubCri_PutParsOneCriterion (Rubrics);
		     HTM_INPUT_TEXT ("Title",RubCri_MAX_CHARS_TITLE,
				     Criterion.Title,
				     HTM_REQUIRED | HTM_SUBMIT_ON_CHANGE,
				     "id=\"Title\""
				     " class=\"INPUT_FULL_NAME INPUT_%s\"",
				     The_GetSuffix ());
		  Frm_EndForm ();
	    HTM_TD_End ();

	    /***** Link to resource *****/
	    HTM_TD_Begin ("class=\"LT\"");
	       Frm_BeginFormAnchor (ActChgLnkCri,Anchor);
		  RubCri_PutParsOneCriterion (Rubrics);
		  RubCri_ShowClipboardToChangeLink (&Criterion.Link,
					            HTM_SUBMIT_ON_CLICK);
	       Frm_EndForm ();
	    HTM_TD_End ();

	    /***** Minimum and maximum values of criterion *****/
	    for (ValueRange  = (Rub_ValueRange_t) 0;
		 ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
		 ValueRange++)
	      {
	       HTM_TD_Begin ("class=\"RT\"");
		  Frm_BeginFormAnchor (RubCri_ActionsValues[ValueRange],Anchor);
		     RubCri_PutParsOneCriterion (Rubrics);
		     HTM_INPUT_FLOAT (Rub_ParValues[ValueRange],
		                      -DBL_MAX,DBL_MAX,Rub_SCORE_STEP,
				      Criterion.Values[ValueRange],
				      HTM_REQUIRED | HTM_SUBMIT_ON_CHANGE,
				      " class=\"INPUT_FLOAT INPUT_%s\"",
				      The_GetSuffix ());
		  Frm_EndForm ();
	       HTM_TD_End ();
	      }

	    /***** Criterion weight *****/
	    HTM_TD_Begin ("class=\"RT\"");
	       Frm_BeginFormAnchor (ActChgWeiCri,Anchor);
		  RubCri_PutParsOneCriterion (Rubrics);
		  HTM_INPUT_FLOAT ("Weight",
				   RubCri_WEIGHT_MIN,
				   RubCri_WEIGHT_MAX,
				   RubCri_WEIGHT_STEP,
				   Criterion.Weight,
				   HTM_REQUIRED | HTM_SUBMIT_ON_CHANGE,
				   " class=\"INPUT_FLOAT INPUT_%s\"",
				   The_GetSuffix ());
	       Frm_EndForm ();
	    HTM_TD_End ();

	 /***** End row *****/
	 HTM_TR_End ();

	 /***** Free anchor string *****/
	 Frm_FreeAnchorStr (&Anchor);
	}

      /***** Write total row *****/
      HTM_TR_Begin (NULL);
	 RubCri_WriteTotalLabel (6);
         RubCri_WriteTotalValue (SumOfWeights);
      HTM_TR_End ();

   /***** End table *****/
   HTM_TABLE_End ();
  }

/*****************************************************************************/
/********************* Write table cell with criterion title *****************/
/*****************************************************************************/

static void RubCri_WriteIndex (const struct RubCri_Criterion *Criterion)
  {
   HTM_TD_Begin ("class=\"RT\"");
      Lay_WriteIndex (Criterion->CriInd,"DAT");
   HTM_TD_End ();
  }

/*****************************************************************************/
/********************* Write table cell with criterion title *****************/
/*****************************************************************************/

static void RubCri_WriteTitle (const struct RubCri_Criterion *Criterion)
  {
   HTM_TD_Begin ("class=\"LT DAT_%s\"",The_GetSuffix ());
      HTM_Txt (Criterion->Title);
   HTM_TD_End ();
  }

/*****************************************************************************/
/********************* Write table cell with criterion link ******************/
/*****************************************************************************/

static void RubCri_WriteLink (const struct RubCri_Criterion *Criterion)
  {
   extern const char *Txt_Invalid_link;

   HTM_TD_Begin ("class=\"LT DAT_%s\"",The_GetSuffix ());
      if (RubCri_CheckIfLinkIsValid (&Criterion->Link))
         Rsc_WriteLinkName (&Criterion->Link,Frm_DONT_PUT_FORM);
      else
         Ale_ShowAlert (Ale_ERROR,Txt_Invalid_link);
   HTM_TD_End ();
  }

/*****************************************************************************/
/***************** Show clipboard to change resource link ********************/
/*****************************************************************************/

static void RubCri_ShowClipboardToChangeLink (const struct Rsc_Link *CurrentLink,
					      HTM_Attributes_t Attributes)
  {
   static struct Rsc_Link EmptyLink =
     {
      .Type = Rsc_NONE,
      .Cod  = -1L,
     };
   MYSQL_RES *mysql_res;
   unsigned NumLink;
   unsigned NumLinks;
   struct Rsc_Link Link;

   /***** Begin list *****/
   HTM_UL_Begin ("class=\"RSC_CLIPBOARD\"");

      if (CurrentLink)	// Editing an existing element
	{
         /***** Current link (empty or not) *****/
	 if (RubCri_CheckIfLinkIsValid (CurrentLink))
	   {
	    /* Current (valid) link */
	    Rsc_WriteRowClipboard (CurrentLink,HTM_CHECKED);

	    if (CurrentLink->Type != Rsc_NONE)
	       /* Row with empty link to remove the current link */
	       Rsc_WriteRowClipboard (&EmptyLink,Attributes);
	   }
	 else
	   {
	    /* Current (invalid) link */
	    Rsc_WriteInvalidRowClipboard ();

	    /* Row with empty link to remove the current link */
	    Rsc_WriteRowClipboard (&EmptyLink,Attributes);
	   }
	}
      else		// Inside form to create a new element
	 /***** Row with empty link *****/
	 Rsc_WriteRowClipboard (&EmptyLink,HTM_CHECKED);

      /***** Get links in clipboard from database and write them *****/
      NumLinks = Rsc_DB_GetClipboard (&mysql_res);
      for (NumLink  = 1;
	   NumLink <= NumLinks;
	   NumLink++)
	{
	 Rsc_GetLinkDataFromRow (mysql_res,&Link);
	 if (RubCri_CheckIfLinkIsValid (&Link))
	    Rsc_WriteRowClipboard (&Link,Attributes);
	}
      DB_FreeMySQLResult (&mysql_res);

   /***** End list *****/
   HTM_UL_End ();
  }

/*****************************************************************************/
/******** Check if a resource link is valid as criterion in a rubric *********/
/*****************************************************************************/

static bool RubCri_CheckIfLinkIsValid (const struct Rsc_Link *Link)
  {
   extern struct Rsc_Property Rsc_Properties[Rsc_NUM_TYPES];

   return Link->Type == Rsc_NONE ||	// Criterion filled out by hand by a teacher
	  (Rsc_Properties[Link->Type].HasScoreForRubrics == Rsc_HAS_SCORE_FOR_RUBRICS &&
	   Link->Cod > 0);		// Only specific links, no generic links
  }

/*****************************************************************************/
/****** Write table cells with minimum and maximum values of criterion *******/
/*****************************************************************************/

static void RubCri_WriteMinimumMaximum (const struct RubCri_Criterion *Criterion)
  {
   Rub_ValueRange_t ValueRange;

   for (ValueRange  = (Rub_ValueRange_t) 0;
	ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	ValueRange++)
     {
      HTM_TD_Begin ("class=\"RT DAT_%s\"",The_GetSuffix ());
	 HTM_Double (Criterion->Values[ValueRange]);
      HTM_TD_End ();
     }
  }

/*****************************************************************************/
/************** Write table cell with weight value of criterion **************/
/*****************************************************************************/

static void RubCri_WriteWeight (const struct RubCri_Criterion *Criterion)
  {
   HTM_TD_Begin ("class=\"RT DAT_%s\"",The_GetSuffix ());
      HTM_Double (Criterion->Weight);
   HTM_TD_End ();
  }

/*****************************************************************************/
/******************** Write table cells with total value *********************/
/*****************************************************************************/

static void RubCri_WriteTotalLabel (unsigned ColSpan)
  {
   extern const char *Txt_Total;

   HTM_TD_Begin ("colspan=\"%u\" class=\"RB LINE_TOP DAT_STRONG_%s\"",
		 ColSpan,The_GetSuffix ());
      HTM_Txt (Txt_Total);
   HTM_TD_End ();
  }

static void RubCri_WriteTotalValue (double Total)
  {
   HTM_TD_Begin ("class=\"RB LINE_TOP DAT_STRONG_%s\"",The_GetSuffix ());
      HTM_Double2Decimals (Total);
   HTM_TD_End ();
  }

/*****************************************************************************/
/********** Recursive function to compute the score of a criterion ***********/
/*****************************************************************************/
// Return Err_ERROR if rubric tree is recursive

Err_SuccessOrError_t RubCri_ComputeAndShowUsrRubricScore (Vie_UsrsViewType_t UsrsViewType,
							  const struct Usr_Data *UsrDat,
							  struct Rub_Rubric *Rubric,
							  Lay_Display_t DisplayRubric,
							  struct Rub_Node **TOS,
							  Act_Action_t NextAction,const char *Anchor,
							  void (*FuncPars) (const void *Args),const void *Args,
							  const struct Rub_Settings *Settings)
  {
   static Err_SuccessOrError_t SuccessOrError[Exi_NUM_EXIST] =
     {
      [Exi_DOES_NOT_EXIST] = Err_SUCCESS,
      [Exi_EXISTS        ] = Err_ERROR,
     };
   Err_SuccessOrError_t RecursiveTree;
   MYSQL_RES *mysql_res;
   unsigned NumCriteria;
   unsigned NumCriterion;
   struct Rub_Rubric ChildRubric;
   struct RubCri_Criterion Criterion;
   double CriterionScore;
   double WeightedScore;
   Usr_Can_t ICanFill = (UsrsViewType == Vie_VIEW_SEL_USR);	// TODO: Not finished. It depends on role...

   /***** Initialize rubric score *****/
   Rubric->Score = 0.0;

   /***** Check that rubric is not yet in the stack *****/
   RecursiveTree = SuccessOrError[Rub_FindRubCodInStack (*TOS,Rubric->RubCod)];

   if (RecursiveTree == Err_SUCCESS)
     {
      /***** Push rubric code in stack *****/
      Rub_PushRubCod (TOS,Rubric->RubCod);

      /***** Get data of rubric criteria from database *****/
      NumCriteria = Rub_DB_GetCriteria (&mysql_res,Rubric->RubCod);

      if (DisplayRubric == Lay_DISPLAY)
	 HTM_TABLE_BeginRightPadding (0);

      for (NumCriterion = 0;
	   NumCriterion < NumCriteria;
	   NumCriterion++)
	{
	 /***** Get criterion data *****/
	 RubCri_GetCriterionDataFromRow (mysql_res,&Criterion);

	 /***** Get/compute criterion score *****/
	 CriterionScore = 0.0;
	 switch (Criterion.Link.Type)
	   {
	    case Rsc_NONE:
	       CriterionScore = Rub_DB_GetScore (UsrDat->UsrCod,Criterion.CriCod);
	       break;
	    case Rsc_EXAM:
	       CriterionScore = ExaRes_GetUsrTotalGradeInExam (UsrDat->UsrCod,
							       Criterion.Link.Cod);	// Exam code
	       break;
	    case Rsc_GAME:
	       CriterionScore = MchRes_GetUsrTotalGradeInGame (UsrDat->UsrCod,
							       Criterion.Link.Cod);	// Game code
	       break;
	    case Rsc_RUBRIC:
	       /* Allocate memory for child rubric */
	       Rub_RubricConstructor (&ChildRubric);

		  /* Get child rubric data */
		  ChildRubric.RubCod = Criterion.Link.Cod;				// Child rubric code
		  Rub_GetRubricDataByCod (&ChildRubric);

		  /* Compute child rubric score recursively */
		  // It's not necessary allocate and get child rubric data
		  switch (RubCri_ComputeAndShowUsrRubricScore (UsrsViewType,UsrDat,
							       &ChildRubric,
							       Lay_DONT_DISPLAY,TOS,
							       NextAction,Anchor,
							       FuncPars,Args,
							       Settings))
		    {
		     case Err_SUCCESS:
			CriterionScore = ChildRubric.Score;
			break;
		     case Err_ERROR:
		     default:
			RecursiveTree = Err_ERROR;
			break;
		    }

	       /* Free memory used for child rubric */
	       Rub_RubricDestructor (&ChildRubric);
	       break;
	    default:
	       break;
	   }

	 /***** Compute weighted score of this criterion *****/
	 if (CriterionScore < Criterion.Values[Rub_MIN])
	    CriterionScore = Criterion.Values[Rub_MIN];
	 else if (CriterionScore > Criterion.Values[Rub_MAX])
	    CriterionScore = Criterion.Values[Rub_MAX];
	 WeightedScore = Criterion.Weight * CriterionScore;
	 Rubric->Score += WeightedScore;	// Update weighted sum

	 /***** Show table row with this criterion score *****/
	 if (DisplayRubric == Lay_DISPLAY)
	   {
	    /****** Column with the score ******/
	    HTM_TR_Begin (NULL);

	       /* Criterion title */
	       HTM_TD_Begin ("class=\"RubCri_TIT\" title=\"%s\"",Criterion.Title);
		  HTM_Txt (Criterion.Title); HTM_Colon (); HTM_SP ();
	       HTM_TD_End ();

	       HTM_TD_Begin ("class=\"LM\"");

		  /* Minimum value */
		  if (Settings->DisplayLimCrit == Lay_DISPLAY)
		    {
		     HTM_SPAN_Begin ("class=\"DAT_SMALL_LIGHT_%s\"",The_GetSuffix ());
			HTM_OpenParenthesis ();
			HTM_DoubleFewDigits (Criterion.Values[Rub_MIN]);
			HTM_Txt ("&le;");
		     HTM_SPAN_End ();
		    }

		  HTM_SPAN_Begin (NULL);

		     switch (Criterion.Link.Type)
		       {
			case Rsc_NONE:
			   switch (ICanFill)
			     {
			      case Usr_CAN:
				    Frm_BeginFormAnchor (NextAction,Anchor);
				       if (FuncPars)
					  FuncPars (Args);
				       Usr_PutParUsrCodEncrypted (UsrDat->EnUsrCod);
				       ParCod_PutPar (ParCod_Cri,Criterion.CriCod);
				       HTM_INPUT_FLOAT ("Score",
							Criterion.Values[Rub_MIN],
							Criterion.Values[Rub_MAX],
							Rub_SCORE_STEP,
							CriterionScore,
							HTM_REQUIRED | HTM_SUBMIT_ON_CHANGE,
							" class=\"INPUT_FLOAT_SMALL INPUT_SMALL_%s\"",
							The_GetSuffix ());
				    Frm_EndForm ();
				 break;
			      case Usr_CAN_NOT:
			      default:
				 HTM_Double2Decimals (CriterionScore);
				 break;
			     }
			   break;
			case Rsc_EXAM:
			case Rsc_GAME:
			case Rsc_RUBRIC:
			   switch (RecursiveTree)
			     {
			      case Err_SUCCESS:
				 HTM_Double2Decimals (CriterionScore);
				 break;
			      case Err_ERROR:
			      default:
				 Err_RecursiveRubric ();
				 break;
			     }
			   break;
			default:
			   Err_WrongType ();
			   break;
		       }

		  /* Maximum value */
		  if (Settings->DisplayLimCrit == Lay_DISPLAY)
		    {
		     HTM_SPAN_Begin ("class=\"DAT_SMALL_LIGHT_%s\"",The_GetSuffix ());
			HTM_Txt ("&le;");
			HTM_DoubleFewDigits (Criterion.Values[Rub_MAX]);
			HTM_CloseParenthesis ();
		     HTM_SPAN_End ();
		    }

		  /* Weight */
		  HTM_SPAN_Begin ("class=\"DAT_SMALL_LIGHT_%s\"",The_GetSuffix ());
		     switch (Settings->DisplayWeights)
		       {
			case Lay_DISPLAY:
			   HTM_Txt ("&times;");
			   HTM_DoubleFewDigits (Criterion.Weight);
			   break;
			case Lay_DONT_DISPLAY:
			default:
			   break;
		       }
		     HTM_Colon ();
		  HTM_SPAN_End ();

	       HTM_TD_End ();

	       /* Wheighted score */
	       HTM_TD_Begin ("class=\"RM\"");
		  HTM_Double2Decimals (WeightedScore);
	       HTM_TD_End ();

	    HTM_TR_End ();
	   }
	}

      if (DisplayRubric == Lay_DISPLAY)
	 HTM_TABLE_End();

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);

      /***** Pop rubric code from stack *****/
      Rub_PopRubCod (TOS);
     }

   /***** Limit total rubric score *****/
   if (Rubric->Score < Rubric->Values[Rub_MIN])
      Rubric->Score = Rubric->Values[Rub_MIN];
   else if (Rubric->Score > Rubric->Values[Rub_MAX])
      Rubric->Score = Rubric->Values[Rub_MAX];

   return RecursiveTree;
  }

/*****************************************************************************/
/***************** Change the score of a rubric criterion ********************/
/*****************************************************************************/

void RubCri_ChangeCriScoreInPrj (void)
  {
   RubCri_ChangeCriterionScore ();

   /***** Show again the project *****/
   Brw_ShowFileBrowsers ();
  }

void RubCri_ChangeCriScoreInRubs (void)
  {
   RubCri_ChangeCriterionScore ();

   /***** Show again table of users and rubrics *****/
   Rub_SeeUsrsRubricBasedGrades ();
  }

static void RubCri_ChangeCriterionScore (void)
  {
   long CriCod;
   double Score;
   long RubCod;
   Usr_Can_t ICanFill = Usr_CAN;	// TODO: Check

   /***** Get user's data *****/
   if (Gbl.Usrs.Other.UsrDat.UsrCod <= 0)
      Usr_GetParOtherUsrCodEncryptedAndGetListIDs ();
   switch (Usr_ChkUsrCodAndGetAllUsrDataFromUsrCod (&Gbl.Usrs.Other.UsrDat,
						    Usr_DONT_GET_PREFS,
						    Usr_DONT_GET_ROLE_IN_CRS))
     {
      case Exi_EXISTS:	// Existing user
	 /***** Get parameters *****/
	 CriCod = ParCod_GetAndCheckPar (ParCod_Cri);
	 Score = RubCri_GetParScore ();

	 /***** Get which rubric match this criterion *****/
	 if ((RubCod = Rub_DB_GetRubCodFromCriCod (CriCod)) <= 0)
	    Err_WrongRubricExit ();

	 /***** Check if rubric belong to this course *****/
	 if (Rub_DB_CheckIfRubricBelongToThisCrs (RubCod) == Exi_DOES_NOT_EXIST)
	    Err_WrongRubricExit ();

	 /***** Update review *****/
	 // switch (Prj_CheckIfICanFillRubric (Prj.PrjCod,WhichRubric))
	 switch (ICanFill)
	   {
	    case Usr_CAN:
	       Rub_DB_UpdateScore (Rsc_NONE,-1L,Gbl.Usrs.Other.UsrDat.UsrCod,CriCod,Score);
	       break;
	    case Usr_CAN_NOT:
	    default:
	       Err_NoPermission ();
	       break;
	   }
	 break;
      case Exi_DOES_NOT_EXIST:
      default:
	 Ale_ShowAlertUserNotFoundOrYouDoNotHavePermission ();
	 break;
     }
  }

/*****************************************************************************/
/***************** Get parameter with score of a criterion *******************/
/*****************************************************************************/

double RubCri_GetParScore (void)
  {
   char ScoreStr[64];
   double DoubleNum;

   /***** Get criterion weight *****/
   Par_GetParText ("Score",ScoreStr,sizeof (ScoreStr) - 1);
   if (Str_GetDoubleFromStr (ScoreStr,&DoubleNum) == Err_SUCCESS)
      return DoubleNum;
   return 0.0;
  }

/*****************************************************************************/
/************************** Get rubric criteria data *************************/
/*****************************************************************************/

void RubCri_GetCriterionDataFromRow (MYSQL_RES *mysql_res,
                                     struct RubCri_Criterion *Criterion)
  {
   MYSQL_ROW row;
   Rub_ValueRange_t ValueRange;

   /***** Get next row from result *****/
   row = mysql_fetch_row (mysql_res);
   /*
   row[0] CriCod
   row[1] RubCod
   row[2] CriInd
   row[3] Source
   row[4] Cod
   row[5] MinVal
   row[6] MaxVal
   row[7] Weight
   row[8] Title
   */
   /***** Get criterion code (row[0]) and rubric code (row[1]) *****/
   if ((Criterion->CriCod = Str_ConvertStrCodToLongCod (row[0])) <= 0)
      Err_WrongCriterionExit ();
   if ((Criterion->RubCod = Str_ConvertStrCodToLongCod (row[1])) <= 0)
      Err_WrongRubricExit ();

   /***** Get criterion index (row[2]) *****/
   Criterion->CriInd = Str_ConvertStrToUnsigned (row[2]);

   /***** Get type (row[3]) and code (row[4]) *****/
   Criterion->Link.Type = Rsc_GetTypeFromString (row[3]);
   Criterion->Link.Cod  = Str_ConvertStrCodToLongCod (row[4]);

   /***** Get criterion minimum and maximum values (row[5], row[6]) *****/
   for (ValueRange  = (Rub_ValueRange_t) 0;
	ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	ValueRange++)
       if (Str_GetDoubleFromStr (row[5 + ValueRange],
				 &Criterion->Values[ValueRange]) == Err_ERROR)
	  Criterion->Values[ValueRange] = 0.0;

   /***** Get criterion weight (row[7]) *****/
   if (Str_GetDoubleFromStr (row[5 + Rub_NUM_VALUES],
			     &Criterion->Weight) == Err_ERROR)
      Criterion->Weight = 0.0;

   /***** Get the title of the criterion (row[8]) *****/
   Str_Copy (Criterion->Title,row[5 + Rub_NUM_VALUES + 1],
             sizeof (Criterion->Title) - 1);
  }

/*****************************************************************************/
/****************** Put table heading for rubric criteria ********************/
/*****************************************************************************/

static void RubCri_PutTableHeadingForSeeing (void)
  {
   extern const char *Txt_No_INDEX;
   extern const char *Txt_Criterion;
   extern const char *Txt_Source;
   extern const char *Txt_Minimum;
   extern const char *Txt_Maximum;
   extern const char *Txt_Weight;

   /***** Begin row *****/
   HTM_TR_Begin (NULL);

      /***** Header cells *****/
      HTM_TH (Txt_No_INDEX ,HTM_HEAD_RIGHT);
      HTM_TH (Txt_Criterion,HTM_HEAD_LEFT );
      HTM_TH (Txt_Source   ,HTM_HEAD_LEFT );
      HTM_TH (Txt_Minimum  ,HTM_HEAD_RIGHT);
      HTM_TH (Txt_Maximum  ,HTM_HEAD_RIGHT);
      HTM_TH (Txt_Weight   ,HTM_HEAD_RIGHT);

   /***** End row *****/
   HTM_TR_End ();
  }

/*****************************************************************************/
/****************** Put table heading for rubric criteria ********************/
/*****************************************************************************/

static void RubCri_PutTableHeadingForEdition (void)
  {
   extern const char *Txt_No_INDEX;
   extern const char *Txt_Criterion;
   extern const char *Txt_Source;
   extern const char *Txt_Minimum;
   extern const char *Txt_Maximum;
   extern const char *Txt_Weight;

   /***** Begin row *****/
   HTM_TR_Begin (NULL);

      /***** Header cells *****/
      HTM_TH_Empty (1);
      HTM_TH (Txt_No_INDEX ,HTM_HEAD_RIGHT);
      HTM_TH (Txt_Criterion,HTM_HEAD_LEFT );
      HTM_TH (Txt_Source   ,HTM_HEAD_LEFT );
      HTM_TH (Txt_Minimum  ,HTM_HEAD_RIGHT);
      HTM_TH (Txt_Maximum  ,HTM_HEAD_RIGHT);
      HTM_TH (Txt_Weight   ,HTM_HEAD_RIGHT);

   /***** End row *****/
   HTM_TR_End ();
  }

/*****************************************************************************/
/*************************** Reset rubric criterion **************************/
/*****************************************************************************/

void RubCri_ResetCriterion (struct RubCri_Criterion *Criterion)
  {
   extern double Rub_DefaultValues[Rub_NUM_VALUES];
   Rub_ValueRange_t ValueRange;

   Criterion->RubCod = -1L;
   Criterion->CriCod = -1L;
   Criterion->CriInd = 0;
   Criterion->Link.Type = Rsc_NONE;
   Criterion->Link.Cod  = -1L;
   for (ValueRange  = (Rub_ValueRange_t) 0;
	ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	ValueRange++)
      Criterion->Values[ValueRange] = Rub_DefaultValues[ValueRange];
   Criterion->Weight = RubCri_WEIGHT_MAX;;
   Criterion->Title[0] = '\0';
  }

/*****************************************************************************/
/***************** Request the removal of a rubric criterion *****************/
/*****************************************************************************/

void RubCri_ReqRemCriterion (void)
  {
   extern const char *Txt_Do_you_really_want_to_remove_the_criterion_X;
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric,&Criterion);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Show question and button to remove question *****/
      Rubrics.RubCod = Rubric.RubCod;
      Ale_ShowAlertRemove (ActRemCri,NULL,
			   RubCri_PutParsOneCriterion,&Rubrics,
			   Txt_Do_you_really_want_to_remove_the_criterion_X,
			   Criterion.Title);

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,&Criterion,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/************************* Remove a rubric criterion *************************/
/*****************************************************************************/

void RubCri_RemoveCriterion (void)
  {
   extern const char *Txt_Criterion_removed;
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   Rub_RubricConstructor (&Rubric);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric,&Criterion);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Remove the criterion *****/
      Rub_DB_RemoveCriterionFromRubric (&Criterion);

      /***** Change indexes of criteria greater than this *****/
      Rub_DB_UpdateCriteriaIndexesInRubricGreaterThan (&Criterion);

      /***** Write message *****/
      Ale_ShowAlert (Ale_SUCCESS,Txt_Criterion_removed);

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,&Criterion,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/*************** Move up position of a criterion in a rubric *****************/
/*****************************************************************************/

void RubCri_MoveUpCriterion (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;
   unsigned CriIndTop;
   unsigned CriIndBottom;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric,&Criterion);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Get criterion index *****/
      CriIndBottom = Rub_DB_GetCriIndFromCriCod (Rubric.RubCod,Criterion.CriCod);

      /***** Move up criterion *****/
      if (CriIndBottom > 1)
	{
	 /* Indexes of criteria to be exchanged */
	 CriIndTop = Rub_DB_GetPrevCriterionIndexInRubric (Rubric.RubCod,CriIndBottom);
	 if (CriIndTop == 0)
	    Err_WrongCriterionIndexExit ();

	 /* Exchange criteria */
	 RubCri_ExchangeCriteria (Rubric.RubCod,CriIndTop,CriIndBottom);
	}
      else
	 Err_MovementNotAllowed ();

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,&Criterion,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/************** Move down position of a criterion in a rubric ****************/
/*****************************************************************************/

void RubCri_MoveDownCriterion (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;
   unsigned CriIndTop;
   unsigned CriIndBottom;
   unsigned MaxCriInd;	// 0 if no criteria

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric,&Criterion);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Get criterion index *****/
      CriIndTop = Rub_DB_GetCriIndFromCriCod (Rubric.RubCod,Criterion.CriCod);

      /***** Get maximum criterion index *****/
      MaxCriInd = Rub_DB_GetMaxCriterionIndexInRubric (Rubric.RubCod);

      /***** Move down criterion *****/
      if (CriIndTop < MaxCriInd)
	{
	 /* Indexes of criteria to be exchanged */
	 CriIndBottom = Rub_DB_GetNextCriterionIndexInRubric (Rubric.RubCod,CriIndTop);
	 if (CriIndBottom == 0)	// 0 means error reading from database
	    Err_WrongCriterionIndexExit ();

	 /* Exchange criteria */
	 RubCri_ExchangeCriteria (Rubric.RubCod,CriIndTop,CriIndBottom);
	}
      else
	 Err_MovementNotAllowed ();

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,&Criterion,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/********* Get and check parameters, rubric data and criterion data **********/
/*****************************************************************************/

static void RubCri_GetAndCheckRubricAndCriterion (struct Rub_Rubrics *Rubrics,
						  struct Rub_Rubric *Rubric,
						  struct RubCri_Criterion *Criterion)
  {
   /***** Get parameters *****/
   Rub_GetPars (Rubrics,Rubric,Rub_CHECK_RUB_COD);
   Rubrics->CriCod = Criterion->CriCod = ParCod_GetAndCheckPar (ParCod_Cri);

   /***** Get rubric data from database *****/
   Rub_GetRubricDataByCod (Rubric);

   /***** Get criterion data from database *****/
   RubCri_GetCriterionDataByCod (Criterion);
   if (Criterion->RubCod != Rubric->RubCod)
      Err_WrongCriterionExit ();
  }

/*****************************************************************************/
/******** Exchange the order of two consecutive criteria in a rubric *********/
/*****************************************************************************/

static void RubCri_ExchangeCriteria (long RubCod,
                                     unsigned CriIndTop,unsigned CriIndBottom)
  {
   long CriCodTop;
   long CriCodBottom;

   /***** Lock table to make the move atomic *****/
   Rub_DB_LockTableCriteria ();

   /***** Get criterion codes of the sets to be moved *****/
   CriCodTop    = Rub_DB_GetCriCodFromCriInd (RubCod,CriIndTop   );
   CriCodBottom = Rub_DB_GetCriCodFromCriInd (RubCod,CriIndBottom);

   /***** Exchange indexes of sets *****/
   /*
   Example:
   CriIndTop    = 1; CriCodTop    = 218
   CriIndBottom = 2; CriCodBottom = 220
                     Step 1              Step 2              Step 3
+--------+--------+ +--------+--------+ +--------+--------+ +--------+--------+
| CriInd | CriCod | | CriInd | CriCod | | CriInd | CriCod | | CriInd | CriCod |
+--------+--------+ +--------+--------+ +--------+--------+ +--------+--------+
|      1 |    218 |>|     -2 |    218 |>|     -2 |    218 |>|      2 |    218 |
|      2 |    220 | |      2 |    220 | |      1 |    220 | |      1 |    220 |
|      3 |    232 | |      3 |    232 | |      3 |    232 | |      3 |    232 |
+--------+--------+ +--------+--------+ +--------+--------+ +--------+--------+
   */
   /* Step 1: change temporarily top index to minus bottom index
              in order to not repeat unique index (RubCod,CriInd) */
   Rub_DB_UpdateCriterionIndex (-((long) CriIndBottom),CriCodTop   ,RubCod);

   /* Step 2: change bottom index to old top index  */
   Rub_DB_UpdateCriterionIndex (  (long) CriIndTop    ,CriCodBottom,RubCod);

   /* Step 3: change top index to old bottom index */
   Rub_DB_UpdateCriterionIndex (  (long) CriIndBottom ,CriCodTop   ,RubCod);

   /***** Unlock table *****/
   DB_UnlockTables ();
  }

/*****************************************************************************/
/***************** Show clipboard to change resource link ********************/
/*****************************************************************************/

void RubCri_ChangeLink (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric,&Criterion);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Get link type and code *****/
      if (Rsc_GetParLink (&Criterion.Link) == Err_SUCCESS)
	{
	 /***** Update link to resource in criterion *****/
	 Rub_DB_UpdateCriterionLink (&Criterion);

	 /***** Remove link from clipboard *****/
	 Rsc_DB_RemoveLinkFromClipboard (&Criterion.Link);
	}

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,&Criterion,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }
