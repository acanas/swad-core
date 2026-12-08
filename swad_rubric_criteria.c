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
				        unsigned MaxCriInd);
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
static void RubCri_ListOneOrMoreCriteriaToFill (Rsc_Type_t RscType,long RscCod,Usr_Can_t ICanFill,
                                                Act_Action_t NextAction,
                                                void (*FuncPars) (const void *Args),const void *Args,
                                                struct Rub_Node **TOS,
					        unsigned NumCriteria,MYSQL_RES *mysql_res);
static void RubCri_WriteIndex (const struct RubCri_Criterion *Criterion,
                               const char *Anchor);
static void RubCri_WriteTitle (const struct RubCri_Criterion *Criterion);
static void RubCri_WriteLink (const struct RubCri_Criterion *Criterion);
static void RubCri_WriteMinimumMaximum (const struct RubCri_Criterion *Criterion);
static void RubCri_WriteTxt (const char *Txt);
static void RubCri_WriteWeight (const struct RubCri_Criterion *Criterion);
static void RubCri_WriteTotalLabel (unsigned ColSpan);
static void RubCri_WriteTotalEmpty (void);
static void RubCri_WriteTotalValue (double Total);

static Err_SuccessOrError_t RubCri_ComputeRubricScore (Rsc_Type_t RscType,long RscCod,long UsrCod,
						       struct Rub_Node **TOS,long RubCod,
						       double *RubricScore);
static void RubCri_ChangeCriterionScore (void);

static void RubCri_PutTableHeadingForSeeing (void);
static void RubCri_PutTableHeadingForEdition (void);
static void RubCri_PutTableHeadingForScoring (void);

static void RubCri_GetAndCheckRubricAndCriterion (struct Rub_Rubrics *Rubrics,
						  struct Rub_Rubric *Rubric);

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
      ParCod_PutPar (ParCod_Cri,((struct Rub_Rubrics *) Rubrics)->Criterion.CriCod);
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

static void RubCri_PutFormNewCriterion (struct Rub_Rubrics *Rubrics,
				        unsigned MaxCriInd)
  {
   extern const char *Rub_ParValues[Rub_NUM_VALUES];
   Rub_ValueRange_t ValueRange;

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
	    HTM_INPUT_TEXT ("Title",RubCri_MAX_CHARS_TITLE,Rubrics->Criterion.Title,
			    HTM_REQUIRED,
			    "id=\"Title\" class=\"INPUT_FULL_NAME INPUT_%s\"",
			    The_GetSuffix ());
	 HTM_TD_End ();

	 /***** Link *****/
	 HTM_TD_Begin ("class=\"LT\"");
	    Rsc_ShowClipboardToChangeLink (NULL,HTM_NO_ATTR);
	 HTM_TD_End ();

	 /***** Minimum and maximum values of the criterion *****/
	 for (ValueRange  = (Rub_ValueRange_t) 0;
	      ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	      ValueRange++)
	   {
	    HTM_TD_Begin ("class=\"RT\"");
	       HTM_INPUT_FLOAT (Rub_ParValues[ValueRange],
				-DBL_MAX,DBL_MAX,Rub_SCORE_STEP,
				Rubrics->Criterion.Values[ValueRange],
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
			     Rubrics->Criterion.Weight,
			     HTM_REQUIRED,
			     " class=\"INPUT_FLOAT INPUT_%s\"",The_GetSuffix ());
	 HTM_TD_End ();

      /***** End row *****/
      HTM_TR_End ();

   /***** End form to create *****/
   Frm_EndFormTable (Btn_CREATE);
  }

/*****************************************************************************/
/**************** Receive form to create a new rubric criterion **************/
/*****************************************************************************/

void RubCri_ReceiveCriterion (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Rubrics.Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);
      Rubrics.Criterion.RubCod = Rubric.RubCod;

      /***** Get rubric data from database *****/
      Rub_GetRubricDataByCod (&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** If I can edit rubrics ==> receive criterion from form *****/
      RubCri_ReceiveCriterionFieldsFromForm (&Rubrics.Criterion);

      if (RubCri_CheckCriterionTitleReceivedFromForm (&Rubrics.Criterion,
						      Rubrics.Criterion.Title) == Err_SUCCESS)
	 RubCri_CreateCriterion (&Rubrics.Criterion);	// Add new criterion to database

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNew_OLD);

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
      /***** Check if old and new titles are the same
	     (this happens when return is pressed without changes) *****/
      if (strcmp (Criterion->Title,NewTitle))	// Different titles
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
   char NewTitle[RubCri_MAX_BYTES_TITLE + 1];

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Rubrics.Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	Err_NoPermissionExit ();

      /***** Receive new title from form *****/
      Par_GetParText ("Title",NewTitle,RubCri_MAX_BYTES_TITLE);

      /***** Check if title should be changed *****/
      if (RubCri_CheckCriterionTitleReceivedFromForm (&Rubrics.Criterion,
						      NewTitle) == Err_SUCCESS)
	{
	 /* Update title and database table */
	 Str_Copy (Rubrics.Criterion.Title,NewTitle,
		   sizeof (Rubrics.Criterion.Title) - 1);
	 Rub_DB_UpdateCriterionTitle (&Rubrics.Criterion);
	}

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNew_OLD);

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
   char ValueStr[64];

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Rubrics.Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);
      Rubrics.Criterion.RubCod = Rubric.RubCod;
      Rubrics.Criterion.CriCod = ParCod_GetAndCheckPar (ParCod_Cri);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Receive new value from form *****/
      Par_GetParText (Rub_ParValues[ValueRange],ValueStr,sizeof (ValueStr) - 1);
      if (Str_GetDoubleFromStr (ValueStr,
				&Rubrics.Criterion.Values[ValueRange]) == Err_ERROR)
	 Rubrics.Criterion.Values[ValueRange] = 0.0;

      /***** Change value *****/
      /* Update the table changing old value by new value */
      Rub_DB_UpdateCriterionValue (&Rubrics.Criterion,ValueRange);

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNew_OLD);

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
   char WeightStr[64];

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Rubrics.Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);
      Rubrics.Criterion.RubCod = Rubric.RubCod;
      Rubrics.Criterion.CriCod = ParCod_GetAndCheckPar (ParCod_Cri);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Receive new weight from form *****/
      Par_GetParText ("Weight",WeightStr,sizeof (WeightStr) - 1);
      if (Str_GetDoubleFromStr (WeightStr,&Rubrics.Criterion.Weight) == Err_ERROR)
	 Rubrics.Criterion.Weight = 0.0;

      /***** Change value *****/
      /* Update the table changing old weight by new weight */
      Rub_DB_UpdateCriterionWeight (&Rubrics.Criterion);

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNew_OLD);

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
   extern const char *Txt_Criteria;
   MYSQL_RES *mysql_res;
   unsigned NumCriteria;

   /***** Get data of rubric criteria from database *****/
   NumCriteria = Rub_DB_GetCriteria (&mysql_res,RubCod);

   /***** Begin box *****/
   Box_BoxBegin (Txt_Criteria,NULL,NULL,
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
				    const struct Rub_Rubric *Rubric)
  {
   extern const char *Hlp_ASSESSMENT_Rubrics_criteria;
   extern const char *Txt_Criteria;
   MYSQL_RES *mysql_res;
   unsigned MaxCriInd;
   unsigned NumCriteria;
   Usr_Can_t ICanEditCriteria = Rub_CheckIfICanEdit ();

   /***** Get maximum criterion index *****/
   MaxCriInd = Rub_DB_GetMaxCriterionIndexInRubric (Rubric->RubCod);

   /***** Get data of rubric criteria from database *****/
   NumCriteria = Rub_DB_GetCriteria (&mysql_res,Rubric->RubCod);

   /***** Begin box *****/
   Box_BoxBegin (Txt_Criteria,NULL,NULL,
		 Hlp_ASSESSMENT_Rubrics_criteria,Box_NOT_CLOSABLE);

      /***** Show table with rubric criteria *****/
      if (NumCriteria)
	 RubCri_ListOneOrMoreCriteriaForEdition (Rubrics,Rubric,
						 MaxCriInd,
						 NumCriteria,mysql_res);

      /***** Put forms to create/edit a criterion *****/
      if (ICanEditCriteria == Usr_CAN)
	 RubCri_PutFormNewCriterion (Rubrics,MaxCriInd);

   /***** End box *****/
   Box_BoxEnd ();

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/**************** List the criteria of a rubric in a project *****************/
/*****************************************************************************/

void RubCri_ListCriteriaToFill (Rsc_Type_t RscType,long RscCod,Usr_Can_t ICanFill,
				Act_Action_t NextAction,
                                void (*FuncPars) (const void *Args),const void *Args,
                                long RubCod)
  {
   MYSQL_RES *mysql_res;
   unsigned NumCriteria;
   struct Rub_Node *TOS = NULL;

   /***** Get data of rubric criteria from database *****/
   NumCriteria = Rub_DB_GetCriteria (&mysql_res,RubCod);

   /***** Show table with rubric criteria *****/
   if (NumCriteria)
     {
      /* Push rubric code in stack */
      Rub_PushRubCod (&TOS,RubCod);

      /* List rubric criteria */
      RubCri_ListOneOrMoreCriteriaToFill (RscType,RscCod,ICanFill,
                                          NextAction,FuncPars,Args,
					  &TOS,
                                          NumCriteria,mysql_res);

      /* Pop rubric code from stack */
      Rub_PopRubCod (&TOS);
     }

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/********************** List rubric criteria for edition *********************/
/*****************************************************************************/

static void RubCri_ListOneOrMoreCriteriaForSeeing (unsigned NumCriteria,
                                                   MYSQL_RES *mysql_res)
  {
   extern const char *Txt_Criteria;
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
	    RubCri_WriteIndex (&Criterion,NULL);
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
   extern const char *Txt_Criteria;
   // Actions to change minimum/maximum criterion values
   static Act_Action_t RubCri_ActionsValues[Rub_NUM_VALUES] =
     {
      [Rub_MIN] = ActChgMinCri,
      [Rub_MAX] = ActChgMaxCri,
     };
   unsigned NumCriterion;
   char *Anchor;
   Rub_ValueRange_t ValueRange;
   double SumOfWeights = 0.0;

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
	 RubCri_GetCriterionDataFromRow (mysql_res,&Rubrics->Criterion);
	 SumOfWeights += Rubrics->Criterion.Weight;

	 /***** Build anchor string *****/
	 Frm_SetAnchorStr (Rubrics->Criterion.CriCod,&Anchor);

	 /***** Begin row *****/
	 HTM_TR_Begin ("class=\"%s\"",The_GetColorRows ());

	    /***** Icons *****/
	    HTM_TD_Begin ("class=\"BT\"");

	       /* Put icon to remove the criterion */
	       Ico_PutContextualIconToRemove (ActReqRemCri,NULL,
					      RubCri_PutParsOneCriterion,Rubrics);

	       /* Put icon to move up the criterion */
	       if (Rubrics->Criterion.CriInd > 1)
	          Ico_PutContextualIconToMove (ActUp_Cri,Anchor,
					       RubCri_PutParsOneCriterion,Rubrics,
					       Mov_UP);
	       else
		  Ico_PutIconMoveNotAllowed (Mov_UP);

	       /* Put icon to move down the criterion */
	       if (Rubrics->Criterion.CriInd < MaxCriInd)
		  Ico_PutContextualIconToMove (ActDwnCri,Anchor,
					       RubCri_PutParsOneCriterion,Rubrics,
					       Mov_DOWN);
	       else
		  Ico_PutIconMoveNotAllowed (Mov_DOWN);

	    HTM_TD_End ();

	    /***** Index *****/
	    RubCri_WriteIndex (&Rubrics->Criterion,Anchor);

	    /***** Title *****/
	    HTM_TD_Begin ("class=\"LT\"");
		  Frm_BeginFormAnchor (ActChgTitCri,Anchor);
		     RubCri_PutParsOneCriterion (Rubrics);
		     HTM_INPUT_TEXT ("Title",RubCri_MAX_CHARS_TITLE,Rubrics->Criterion.Title,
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
		  Rsc_ShowClipboardToChangeLink (&Rubrics->Criterion.Link,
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
				      Rubrics->Criterion.Values[ValueRange],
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
				   Rubrics->Criterion.Weight,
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
/********************* List rubric criteria to fill them *********************/
/*****************************************************************************/

static void RubCri_ListOneOrMoreCriteriaToFill (Rsc_Type_t RscType,long RscCod,Usr_Can_t ICanFill,
                                                Act_Action_t NextAction,
                                                void (*FuncPars) (const void *Args),const void *Args,
                                                struct Rub_Node **TOS,
					        unsigned NumCriteria,MYSQL_RES *mysql_res)
  {
   extern const char *Txt_Criteria;
   struct RubCri_Criterion Criterion;
   unsigned NumCriterion;
   char *Anchor;
   double CriterionScore;
   double WeightedScore;
   double SumOfWeights = 0.0;
   double SumOfScores  = 0.0;
   double WeightedSum  = 0.0;

   /***** Write the heading *****/
   RubCri_PutTableHeadingForScoring ();

   /***** Write rows *****/
   for (NumCriterion = 0, The_ResetRowColor ();
	NumCriterion < NumCriteria;
	NumCriterion++, The_ChangeRowColor ())
     {
      /***** Get criterion data *****/
      RubCri_GetCriterionDataFromRow (mysql_res,&Criterion);

      /***** Build anchor string *****/
      Frm_SetAnchorStr (Criterion.CriCod,&Anchor);

      /***** Begin row *****/
      HTM_TR_Begin ("class=\"%s\"",The_GetColorRows ());

	 /***** Index, title, link *****/
	 RubCri_WriteIndex (&Criterion,Anchor);
	 RubCri_WriteTitle (&Criterion);
         RubCri_WriteLink (&Criterion);

	 /***** Criterion score *****/
	 HTM_TD_Begin ("class=\"RT NO_BR\"");

	    /* Minimum value */
	    HTM_SPAN_Begin ("class=\"DAT_LIGHT_%s\"",The_GetSuffix ());
	       HTM_Double (Criterion.Values[Rub_MIN]);
	       HTM_Txt ("&le;");
	       HTM_NBSP ();
	    HTM_SPAN_End ();

	    switch (Criterion.Link.Type)
	      {
	       case Rsc_NONE:
		  CriterionScore = Rub_DB_GetScoreOfType (RscType,RscCod,-1L,Criterion.CriCod);
		  switch (ICanFill)
		    {
		     case Usr_CAN:
			Frm_BeginFormAnchor (NextAction,Anchor);
			   if (FuncPars)
			      FuncPars (Args);
			   ParCod_PutPar (ParCod_Cri,Criterion.CriCod);
			   HTM_INPUT_FLOAT ("Score",
					    Criterion.Values[Rub_MIN],
					    Criterion.Values[Rub_MAX],
					    Rub_SCORE_STEP,
					    CriterionScore,
					    HTM_REQUIRED | HTM_SUBMIT_ON_CHANGE,
					    " class=\"INPUT_FLOAT INPUT_%s\"",
					    The_GetSuffix ());
			Frm_EndForm ();
			break;
		     case Usr_CAN_NOT:
		     default:
			HTM_SPAN_Begin ("class=\"DAT_%s\"",The_GetSuffix ());
			   HTM_Double2Decimals (CriterionScore);
			HTM_SPAN_End ();
			break;
		    }
		  break;
	       case Rsc_RUBRIC:
		  switch (RubCri_ComputeRubricScore (RscType,RscCod,-1L,
						     TOS,Criterion.Link.Cod,
						     &CriterionScore))
		    {
		     case Err_SUCCESS:
			HTM_SPAN_Begin ("class=\"DAT_%s\"",The_GetSuffix ());
			   HTM_Double2Decimals (CriterionScore);
			HTM_SPAN_End ();
			break;
		     case Err_ERROR:
		     default:
			Err_RecursiveRubric ();
			break;
		    }
		  break;
	       default:
		  Err_NoPermission ();
		  break;
	      }

	    /* Maximum value */
	    HTM_SPAN_Begin ("class=\"DAT_LIGHT_%s\"",The_GetSuffix ());
	       HTM_NBSP ();
	       HTM_Txt ("&le;");
	       HTM_Double (Criterion.Values[Rub_MAX]);
	    HTM_SPAN_End ();

	 HTM_TD_End ();

	 /***** Weight *****/
         RubCri_WriteTxt ("&times;");
	 RubCri_WriteWeight (&Criterion);

	 /***** Weighted score *****/
         RubCri_WriteTxt ("=");
	 HTM_TD_Begin ("class=\"RT DAT_%s\"",The_GetSuffix ());
	    WeightedScore = CriterionScore * Criterion.Weight;
	    HTM_Double2Decimals (WeightedScore);
	 HTM_TD_End ();

      /***** End row *****/
      HTM_TR_End ();

      /***** Update totals *****/
      SumOfWeights += Criterion.Weight;
      SumOfScores  += CriterionScore;
      WeightedSum  += WeightedScore;
     }

   /***** Write total row *****/
   HTM_TR_Begin (NULL);
      RubCri_WriteTotalLabel (3);
      RubCri_WriteTotalValue (SumOfScores);
      RubCri_WriteTotalEmpty ();
      RubCri_WriteTotalValue (SumOfWeights);
      RubCri_WriteTotalEmpty ();
      RubCri_WriteTotalValue (WeightedSum);
   HTM_TR_End ();
  }

/*****************************************************************************/
/********************* Write table cell with criterion title *****************/
/*****************************************************************************/

static void RubCri_WriteIndex (const struct RubCri_Criterion *Criterion,
                               const char *Anchor)
  {
   HTM_TD_Begin ("class=\"RT\"");
      if (Anchor)
         HTM_ARTICLE_Begin (Anchor);
      Lay_WriteIndex (Criterion->CriInd,"DAT");
      if (Anchor)
         HTM_ARTICLE_End ();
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
   HTM_TD_Begin ("class=\"LT DAT_%s\"",The_GetSuffix ());
      Rsc_WriteLinkName (&Criterion->Link,Frm_DONT_PUT_FORM);
   HTM_TD_End ();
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
/********************** Write table cell with a text *************************/
/*****************************************************************************/

static void RubCri_WriteTxt (const char *Txt)
  {
   HTM_TD_Begin ("class=\"CT DAT_%s\"",The_GetSuffix ());
      HTM_Txt (Txt);
   HTM_TD_End ();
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

static void RubCri_WriteTotalEmpty (void)
  {
   HTM_TD_Begin ("class=\"RB LINE_TOP\"");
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

static Err_SuccessOrError_t RubCri_ComputeRubricScore (Rsc_Type_t RscType,long RscCod,long UsrCod,
						       struct Rub_Node **TOS,long RubCod,
						       double *RubricScore)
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
   struct RubCri_Criterion Criterion;
   double CriterionScore;

   /***** Initialize rubric score *****/
   *RubricScore = 0.0;

   /***** Check that rubric is not yet in the stack *****/
   RecursiveTree = SuccessOrError[Rub_FindRubCodInStack (*TOS,RubCod)];

   if (RecursiveTree == Err_SUCCESS)
     {
      /***** Push rubric code in stack *****/
      Rub_PushRubCod (TOS,RubCod);

      /***** Get data of rubric criteria from database *****/
      NumCriteria = Rub_DB_GetCriteria (&mysql_res,RubCod);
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
	       CriterionScore = Rub_DB_GetScoreOfType (RscType,RscCod,UsrCod,Criterion.CriCod);
	       break;
	    case Rsc_RUBRIC:
	       if (RubCri_ComputeRubricScore (RscType,RscCod,UsrCod,
					      TOS,Criterion.Link.Cod,
					      &CriterionScore) == Err_ERROR)
		  RecursiveTree = Err_ERROR;
	       break;
	    default:
	       break;
	   }

	 /***** Compute score of this criterion in the child rubric *****/
	 *RubricScore += Criterion.Weight * CriterionScore;	// Update weighted sum
	}

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);

      /***** Pop rubric code from stack *****/
      Rub_PopRubCod (TOS);
     }

   return RecursiveTree;
  }

/*****************************************************************************/
/********** Recursive function to compute the score of a criterion ***********/
/*****************************************************************************/
// Return Err_ERROR if rubric tree is recursive

Err_SuccessOrError_t RubCri_ComputeAndShowUsrRubricScore (const struct Usr_Data *UsrDat,
							  long RubCod,
							  Lay_Show_t ShowRubric,
							  struct Rub_Node **TOS,
							  Act_Action_t ActionChgSco,
							  void (*FuncPars) (const void *Args),const void *Args,
							  double *RubricScore)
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
   struct RubCri_Criterion Criterion;
   char *Anchor;
   double CriterionScore;
   double WeightedScore;
   Usr_Can_t ICanFill = Usr_CAN;	// TODO: Pass as an argument

   /***** Initialize rubric score *****/
   *RubricScore = 0.0;

   /***** Check that rubric is not yet in the stack *****/
   RecursiveTree = SuccessOrError[Rub_FindRubCodInStack (*TOS,RubCod)];

   if (RecursiveTree == Err_SUCCESS)
     {
      /***** Push rubric code in stack *****/
      Rub_PushRubCod (TOS,RubCod);

      /***** Get data of rubric criteria from database *****/
      NumCriteria = Rub_DB_GetCriteria (&mysql_res,RubCod);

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
	       if (RubCri_ComputeAndShowUsrRubricScore (UsrDat,
							Criterion.Link.Cod, 		// Rubric code
							Lay_DONT_SHOW,TOS,
							ActionChgSco,
							FuncPars,Args,
							&CriterionScore) == Err_ERROR)
		  RecursiveTree = Err_ERROR;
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
	 *RubricScore += WeightedScore;	// Update weighted sum

	 /***** Show table column with this criterion score *****/
	 if (ShowRubric == Lay_SHOW)
	   {
	    /****** Column with the score ******/
	    HTM_DIV_Begin ("class=\"RM DAT_SMALL_NOBR_%s\"",The_GetSuffix ());

	       /***** Build anchor string *****/
	       if (asprintf (&Anchor,"cod_%s_%ld",UsrDat->EnUsrCod,Criterion.CriCod) < 0)
		  Err_NotEnoughMemoryExit ();
	       HTM_ARTICLE_Begin (Anchor);

		  HTM_SPAN_Begin ("class=\"RubCri_TIT\" title=\"%s\"",Criterion.Title);
		     HTM_Txt (Criterion.Title);
		  HTM_SPAN_End ();
		  HTM_Colon (); HTM_SP ();

		  /* Minimum value */
		  /*
		  HTM_SPAN_Begin ("class=\"DAT_SMALL_LIGHT_%s\"",The_GetSuffix ());
		     HTM_OpenParenthesis ();
		     HTM_Double2Decimals (Criterion.Values[RubCri_MIN]);
		     HTM_Txt ("&le;");
		  HTM_SPAN_End ();
		  */

		  switch (Criterion.Link.Type)
		    {
		     case Rsc_NONE:
			switch (ICanFill)
			  {
			   case Usr_CAN:
				 Frm_BeginFormAnchor (ActionChgSco,Anchor);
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
		  /*
		  HTM_SPAN_Begin ("class=\"DAT_SMALL_LIGHT_%s\"",The_GetSuffix ());
		     HTM_Txt ("&le;");
		     HTM_Double2Decimals (Criterion.Values[RubCri_MAX]);
		     HTM_CloseParenthesis ();
		  HTM_SPAN_End ();
		  */

		  /* Wheighted score */
		  HTM_SPAN_Begin ("class=\"DAT_SMALL_LIGHT_%s\"",The_GetSuffix ());
		     HTM_Txt ("&times;");
		     HTM_Double2Decimals (Criterion.Weight);
		     HTM_Char ('=');
		  HTM_SPAN_End ();
		  HTM_Double2Decimals (WeightedScore);

	       HTM_ARTICLE_End ();
	       free (Anchor);

	    HTM_DIV_End ();
	   }
	}

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);

      /***** Pop rubric code from stack *****/
      Rub_PopRubCod (TOS);
     }

   return RecursiveTree;
  }

/*****************************************************************************/
/***************** Change the score of a rubric criterion ********************/
/*****************************************************************************/

void RubCri_ChangeCriScoreInPrjs (void)
  {
   RubCri_ChangeCriterionScore ();

   /***** Show again the project *****/
   Brw_ShowFileBrowsers ();
  }

void RubCri_ChangeCriScoreInRubs (void)
  {
   RubCri_ChangeCriterionScore ();

   /***** Show again table of users and rubrics *****/
   Rub_ListUsrsRubrics ();
  }

static void RubCri_ChangeCriterionScore (void)
  {
   long CriCod;
   double Score;
   // long RubCod;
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
	 // if ((RubCod = Rub_DB_GetRubCodFromCriCod (CriCod)) <= 0)
	 //    Err_WrongRubricExit ();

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
/****************** Put table heading for rubric criteria ********************/
/*****************************************************************************/

static void RubCri_PutTableHeadingForScoring (void)
  {
   extern const char *Txt_No_INDEX;
   extern const char *Txt_Criterion;
   extern const char *Txt_Source;
   extern const char *Txt_Weight;
   extern const char *Txt_Score;
   extern const char *Txt_Grade;

   /***** Begin row *****/
   HTM_TR_Begin (NULL);

      /***** Header cells *****/
      HTM_TH (Txt_No_INDEX ,HTM_HEAD_RIGHT);
      HTM_TH (Txt_Criterion,HTM_HEAD_LEFT );
      HTM_TH (Txt_Source   ,HTM_HEAD_LEFT );
      HTM_TH (Txt_Score    ,HTM_HEAD_RIGHT);
      HTM_TH_Empty (1);
      HTM_TH (Txt_Weight   ,HTM_HEAD_RIGHT);
      HTM_TH_Empty (1);
      HTM_TH (Txt_Grade    ,HTM_HEAD_RIGHT);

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

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Rubrics.Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Show question and button to remove question *****/
      Rubrics.RubCod = Rubric.RubCod;
      Ale_ShowAlertRemove (ActRemCri,NULL,
			   RubCri_PutParsOneCriterion,&Rubrics,
			   Txt_Do_you_really_want_to_remove_the_criterion_X,
			   Rubrics.Criterion.Title);

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNew_OLD);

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

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   Rub_RubricConstructor (&Rubric);
   RubCri_ResetCriterion (&Rubrics.Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Remove the criterion from all tables *****/
      /* Remove questions associated to criterion */
      // Exa_DB_RemoveAllSetQuestionsFromSet (Criterion.CriCod,Criterion.RubCod);

      /* Remove the criterion itself */
      Rub_DB_RemoveCriterionFromRubric (&Rubrics.Criterion);

      /* Change indexes of criteria greater than this */
      Rub_DB_UpdateCriteriaIndexesInRubricGreaterThan (&Rubrics.Criterion);

      /***** Write message *****/
      Ale_ShowAlert (Ale_SUCCESS,Txt_Criterion_removed);

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNew_OLD);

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
   unsigned CriIndTop;
   unsigned CriIndBottom;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Rubrics.Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Get criterion index *****/
      CriIndBottom = Rub_DB_GetCriIndFromCriCod (Rubric.RubCod,Rubrics.Criterion.CriCod);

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
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNew_OLD);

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
   unsigned CriIndTop;
   unsigned CriIndBottom;
   unsigned MaxCriInd;	// 0 if no criteria

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Rubrics.Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Get criterion index *****/
      CriIndTop = Rub_DB_GetCriIndFromCriCod (Rubric.RubCod,Rubrics.Criterion.CriCod);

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
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/********* Get and check parameters, rubric data and criterion data **********/
/*****************************************************************************/

static void RubCri_GetAndCheckRubricAndCriterion (struct Rub_Rubrics *Rubrics,
						  struct Rub_Rubric *Rubric)
  {
   /***** Get parameters *****/
   Rub_GetPars (Rubrics,Rubric,Rub_CHECK_RUB_COD);
   Rubrics->Criterion.CriCod = ParCod_GetAndCheckPar (ParCod_Cri);

   /***** Get rubric data from database *****/
   Rub_GetRubricDataByCod (Rubric);
   if (Rubric->HieCod != Gbl.Hie.Node[Hie_CRS].HieCod)
      Err_WrongRubricExit ();

   /***** Get criterion data from database *****/
   RubCri_GetCriterionDataByCod (&Rubrics->Criterion);
   if (Rubrics->Criterion.RubCod != Rubric->RubCod)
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

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Rubrics.Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get and check parameters *****/
      RubCri_GetAndCheckRubricAndCriterion (&Rubrics,&Rubric);

      /***** Check if rubric is editable *****/
      if (Rub_CheckIfICanEdit () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Get link type and code *****/
      if (Rsc_GetParLink (&Rubrics.Criterion.Link) == Err_SUCCESS)
	{
	 /***** Update link to resource in criterion *****/
	 Rub_DB_UpdateCriterionLink (&Rubrics.Criterion);

	 /***** Remove link from clipboard *****/
	 Rsc_DB_RemoveLinkFromClipboard (&Rubrics.Criterion.Link);
	}

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNew_OLD);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }
