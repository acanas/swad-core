// swad_rubric.c: assessment rubrics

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
#include <stddef.h>		// For NULL
#include <stdlib.h>		// For free, malloc

#include "swad_action_list.h"
#include "swad_autolink.h"
#include "swad_box.h"
#include "swad_browser.h"
#include "swad_constant.h"
#include "swad_database.h"
#include "swad_error.h"
#include "swad_figure.h"
#include "swad_form.h"
#include "swad_global.h"
#include "swad_ID.h"
#include "swad_pagination.h"
#include "swad_parameter.h"
#include "swad_parameter_code.h"
#include "swad_photo.h"
#include "swad_resource.h"
#include "swad_rubric.h"
#include "swad_rubric_criteria.h"
#include "swad_rubric_database.h"
#include "swad_setting_database.h"

/*****************************************************************************/
/************** External global variables from others modules ****************/
/*****************************************************************************/

extern struct Globals Gbl;

/*****************************************************************************/
/******************************* Public constants ****************************/
/*****************************************************************************/

// Default values minimum/maximum values
double Rub_DefaultValues[Rub_NUM_VALUES] =
  {
   [Rub_MIN] =  0.0,
   [Rub_MAX] = 10.0,
  };

extern const char *Txt_Minimum;
extern const char *Txt_Maximum;
const char **Rub_LabelValues[Rub_NUM_VALUES] =
  {
   [Rub_MIN] = &Txt_Minimum,
   [Rub_MAX] = &Txt_Maximum,
  };

// Form parameters for minimum/maximum criterion values
const char *Rub_ParValues[Rub_NUM_VALUES] =
  {
   [Rub_MIN] = "MinVal",
   [Rub_MAX] = "MaxVal",
  };

/*****************************************************************************/
/****************************** Private constants ****************************/
/*****************************************************************************/

static unsigned Rub_ColSpan[Lay_NUM_SHOW] =
  {
   [Lay_UNKNOWN     ] = 3,
   [Lay_DONT_DISPLAY] = 3,
   [Lay_DISPLAY     ] = 4,
  };

/*****************************************************************************/
/***************************** Private prototypes ****************************/
/*****************************************************************************/

static void Rub_SeeAllRubrics (Act_Action_t NextAction);

static void Rub_PutIconsSelectUsrs (const void *Rubrics);
static void Rub_PutIconsListRubrics (const void *Rubrics);
static void Rub_PutIconToCreateNewRubric (const struct Rub_Rubrics *Rubrics);
static void Rub_PutParsToCreateNewRubric (const void *Rubrics);
static void Rub_PutParsToListUsrsRubrics (__attribute__((unused)) const void *Args);

static void Rub_SeeOneRubric (Act_Action_t NextAction);

static void Rub_ShowRubricMainData (struct Rub_Rubrics *Rubrics,
				    struct Rub_Rubric *Rubric,
				    Act_Action_t NextAction,
				    long SelectedRubCod,
				    Lay_ShowingOneOrSeveral_t ShowingOneOrSeveral);

static void Rub_PutIconsViewingOneRubric (const void *Rubrics);
static void Rub_PutIconsEditingOneRubric (const void *Rubrics);
static void Rub_PutIconsToRemEditOneRubric (const struct Rub_Rubrics *Rubrics);
static void Rub_WriteAuthor (const struct Rub_Rubric *Rubric);

static void Rub_ExchangeRubrics (unsigned RubIndTop,unsigned RubIndBottom);

static void Rub_RemoveRubricFromAllTables (long RubCod);

static void Rub_PutFormEditionRubric (const struct Rub_Rubrics *Rubrics,
				      const struct Rub_Rubric *Rubric,
			              OldNew_OldNew_t OldNewRubric);
static void Rub_ReceiveRubricFieldsFromForm (struct Rub_Rubric *Rubric);
static Err_SuccessOrError_t Rub_CheckRubricFieldsReceivedFromForm (const struct Rub_Rubric *Rubric);

static void Rub_CreateRubric (struct Rub_Rubric *Rubric);
static void Rub_UpdateRubric (struct Rub_Rubric *Rubric);

static Err_SuccessOrError_t Rub_CheckIfRecursiveTree (long RubCod,struct Rub_Node **TOS);

//-------------------------- Listing users rubrics -----------------------------
static void Rub_PutFormToSelectUsrsToSeeRubricBasedGrades (__attribute__((unused)) void *Args);
static void Rub_GetUsrsAndListOrPrintRubricsCrs (Vie_UsrsViewType_t UsrsViewType);
static void Rub_ViewOrPrintUsrsRubricBasedGrades (void *UsrsViewType);
static void Rub_ViewOrPrintMyRubricBasedGrades (Vie_UsrsViewType_t UsrsViewType);

static void Rub_GetParCodsSeveralRubs (const struct Rub_Rubrics *Rubrics,
				       struct Rub_ListRubCods *LstRubsSel);
static void Rub_GetMyRubCodsInThisCrsFromDB (struct Rub_ListRubCods *LstRubsSel);
static HTM_Attributes_t Rub_Checked (const struct Rub_ListRubCods *LstRubsSel,
				     long RubCod);

static void Rub_WriteRubricsTableHead (struct Rub_Rubrics *Rubrics,
				       const struct Rub_ListRubCods *LstRubsSel,
				       Act_Action_t NextAction,
				       Lay_Display_t DisplayPhotos);
static void Rub_PutLinkRubric (const struct Rub_Rubric *Rubric,
			       Act_Action_t NextAction);
static void Rub_WriteRowUsrTableRubrics (struct Rub_Rubrics *Rubrics,
					 struct Rub_ListRubCods *LstRubsSel,
					 Vie_UsrsViewType_t UsrsViewType,
					 Act_Action_t NextAction,
					 void (*FuncPars) (const void *Args),const void *Args,
					 unsigned NumUsr,struct Usr_Data *UsrDat,
					 const struct Rub_Settings *Settings);
static void Rub_PutIconsUsrsRubricBasedGrades (__attribute__((unused)) const void *Args);
static void Rub_PutParsToPrintUsrsRubricBasedGrades (__attribute__((unused)) const void *Args);
static void Rub_PutIconsMyRubricBasedGrades (__attribute__((unused)) const void *Args);

/*****************************************************************************/
/*************************** Reset rubrics context ***************************/
/*****************************************************************************/

void Rub_ResetRubrics (struct Rub_Rubrics *Rubrics)
  {
   Rubrics->LstReadStatus = Cac_INVALID;// List not read from database
   Rubrics->Num           = 0;		// Total number of rubrics
   Rubrics->Lst           = NULL;	// List of rubrics
   Rubrics->ThisPage      = 0;
   Rubrics->RubCod	  = -1L;
   Rubrics->RubInd	  = 0;
   Rubrics->MaxRubInd	  = 0;
   Rubrics->CriCod	  = -1L;
  }

/*****************************************************************************/
/************************ Rubric constructor/destructor **********************/
/*****************************************************************************/

void Rub_RubricConstructor (struct Rub_Rubric *Rubric)
  {
   Rub_ValueRange_t ValueRange;

   /***** Initialize to empty rubric *****/
   Rubric->RubCod = -1L;
   Rubric->HieCod = -1L;	// Course code
   Rubric->UsrCod = -1L;
   Rubric->RubInd =  0;
   for (ValueRange  = (Rub_ValueRange_t) 0;
	ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	ValueRange++)
      Rubric->Values[ValueRange] = Rub_DefaultValues[ValueRange];
   Rubric->Score = 0.0;
   Rubric->Title[0] = '\0';

   /***** Allocate memory for rubric text *****/
   if ((Rubric->Txt = malloc (Cns_MAX_BYTES_TEXT + 1)) == NULL)
      Err_NotEnoughMemoryExit ();
   Rubric->Txt[0] = '\0';
  }

void Rub_RubricDestructor (struct Rub_Rubric *Rubric)
  {
   /***** Free memory used for rubric text *****/
   if (Rubric->Txt != NULL)
     {
      free (Rubric->Txt);
      Rubric->Txt = NULL;
     }
  }

/*****************************************************************************/
/***************************** Show all rubrics ******************************/
/*****************************************************************************/

void Rub_SeeAllRubricsStd (void)
  {
   Rub_SeeAllRubrics (ActSeeOneRubStd);
  }

void Rub_SeeAllRubricsTch (void)
  {
   Rub_SeeAllRubrics (ActSeeOneRubTch);
  }

static void Rub_SeeAllRubrics (Act_Action_t NextAction)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);

   /***** Get parameters *****/
   Rub_GetPars (&Rubrics,&Rubric,Rub_DONT_CHECK_RUB_COD);

   /***** Show all rubrics *****/
   Rubrics.RubCod = Rubric.RubCod;
   Rub_ListAllRubrics (&Rubrics,NextAction);
  }

/*****************************************************************************/
/******************************* List all rubrics ****************************/
/*****************************************************************************/

void Rub_ListAllRubrics (struct Rub_Rubrics *Rubrics,Act_Action_t NextAction)
  {
   extern const char *Hlp_ASSESSMENT_Rubrics;
   extern const char *Txt_Rubrics;
   extern const char *Txt_Rubric;
   extern const char *Txt_No_rubrics;
   struct Pag_Pagination Pagination;
   unsigned NumRubric;
   struct Rub_Rubric Rubric;
   long SelectedRubCod = Rubrics->RubCod;

   /***** Get list of rubrics *****/
   Rub_GetListRubrics (Rubrics);

   /***** Get maximum rubric index *****/
   Rubrics->MaxRubInd = Rub_DB_GetMaxRubricIndexInThisCrs ();

   /***** Compute variables related to pagination *****/
   Pagination.NumItems = Rubrics->Num;
   Pagination.ThisPage = Rubrics->ThisPage;
   Pag_CalculatePagination (&Pagination);
   Rubrics->ThisPage = Pagination.ThisPage;

   /***** Begin box *****/
   Box_BoxBegin (Txt_Rubrics,Rub_PutIconsListRubrics,Rubrics,
                 Hlp_ASSESSMENT_Rubrics,Box_NOT_CLOSABLE);

      /***** Write links to pages *****/
      Pag_WriteLinksToPagesCentered (Pag_RUBRICS,&Pagination,Rubrics,-1L);

      if (Rubrics->Num)
	{
	 /***** Begin table *****/
	 HTM_TABLE_BeginWideMarginPadding (5);

	    /***** Table head *****/
	    HTM_TR_Begin (NULL);

               HTM_TH_Span (NULL	,HTM_HEAD_CENTER,1,1,"CONTEXT_COL");	// Column for contextual icons
	       HTM_TH_Span (Txt_Rubric	,HTM_HEAD_LEFT	,1,2,NULL);

	    HTM_TR_End ();

	    /***** Write all rubrics *****/
	    for (NumRubric  = Pagination.FirstItemVisible;
		 NumRubric <= Pagination.LastItemVisible;
		 NumRubric++)
	      {
	       /***** Allocate memory for rubric *****/
	       Rub_RubricConstructor (&Rubric);

		  /***** Get rubric data *****/
		  Rubric.RubCod = Rubrics->Lst[NumRubric - 1];
		  Rub_GetRubricDataByCod (&Rubric);

		  /***** Show main data of this rubric *****/
		  Rub_ShowRubricMainData (Rubrics,&Rubric,NextAction,
					  SelectedRubCod,Lay_SHOWING_SEVERAL);

	       /***** Free memory used for rubric *****/
	       Rub_RubricDestructor (&Rubric);
	      }

	 /***** End table *****/
	 HTM_TABLE_End ();
	}
      else	// No rubrics created
	 Ale_ShowAlert (Ale_INFO,Txt_No_rubrics);

      /***** Write again links to pages *****/
      Pag_WriteLinksToPagesCentered (Pag_RUBRICS,&Pagination,Rubrics,-1L);

   /***** End box *****/
   Box_BoxEnd ();

   /***** Free list of rubrics *****/
   Rub_FreeListRubrics (Rubrics);
  }

/*****************************************************************************/
/************************ Check if I can edit rubrics ************************/
/*****************************************************************************/

Usr_Can_t Rub_CheckIfICanEditRubrics (void)
  {
   static Usr_Can_t ICanEditRubrics[Rol_NUM_ROLES] =
     {
      [Rol_UNK    ] = Usr_CAN_NOT,
      [Rol_GST    ] = Usr_CAN_NOT,
      [Rol_USR    ] = Usr_CAN_NOT,
      [Rol_STD    ] = Usr_CAN_NOT,
      [Rol_NET    ] = Usr_CAN_NOT,
      [Rol_TCH    ] = Usr_CAN,
      [Rol_DEG_ADM] = Usr_CAN_NOT,
      [Rol_CTR_ADM] = Usr_CAN_NOT,
      [Rol_INS_ADM] = Usr_CAN_NOT,
      [Rol_SYS_ADM] = Usr_CAN,
     };

   return ICanEditRubrics[Gbl.Usrs.Me.Role.Logged];
  }

/*****************************************************************************/
/*********************** Check if edition is possible ************************/
/*****************************************************************************/

Usr_Can_t Rub_CheckIfICanEdit (void)
  {
   if (Rub_CheckIfICanEditRubrics () == Usr_CAN)
     {
      /***** Rubric is editable only if ... *****/
      // TODO: Change to control that a rubric is not edited in some circunstances?
      /*
      return Rubric->NumCriteria == 0 ||
	     Rubric->NumCriteria != 0;
      */
      return Usr_CAN;
     }

   return Usr_CAN_NOT;	// Rubrics are not editable
  }

/*****************************************************************************/
/*************** Put contextual icons in requesting users box ****************/
/*****************************************************************************/

static void Rub_PutIconsSelectUsrs (const void *Rubrics)
  {
   if (Rubrics)
     {
      /***** Icon to view rubrics *****/
      Ico_PutContextualIconToView (ActSeeAllRubTch,NULL,NULL,NULL);

      /***** Put icon to get resource link *****/
      Ico_PutContextualIconToGetLink (ActReqLnkRub,NULL,Rub_PutPars,Rubrics);

      /***** Put icon to show a figure *****/
      Fig_PutIconToShowFigure (Fig_RUBRICS);
     }
  }

/*****************************************************************************/
/****************** Put contextual icons in list of rubrics ******************/
/*****************************************************************************/

static void Rub_PutIconsListRubrics (const void *Rubrics)
  {
   Usr_Can_t ICanEditRubrics;

   if (Rubrics)
     {
      ICanEditRubrics = Rub_CheckIfICanEditRubrics ();

      if (ICanEditRubrics == Usr_CAN)
	{
         /***** Put icon to create a new rubric *****/
	 Rub_PutIconToCreateNewRubric ((const struct Rub_Rubrics *) Rubrics);

	 /***** Put icon to view resource clipboard *****/
	 Rsc_PutIconToViewClipboard ();
	}

      /***** Put icon to show students list *****/
      if (((struct Rub_Rubrics *) Rubrics)->Num)
	 switch (Gbl.Usrs.Me.Role.Logged)
	   {
	    case Rol_STD:
	       Ico_PutContextualIconToShowResults (ActSeeMyGra,NULL,NULL,NULL);
	       break;
	    case Rol_NET:
	    case Rol_TCH:
	    case Rol_SYS_ADM:
	       Ico_PutContextualIconToShowResults (ActReqUsrGra,NULL,
						   Rub_PutParsToListUsrsRubrics,NULL);
	       break;
	    default:
	       break;
	   }

      /***** Put icon to get resource link *****/
      if (ICanEditRubrics == Usr_CAN)
         Ico_PutContextualIconToGetLink (ActReqLnkRub,NULL,Rub_PutPars,Rubrics);

      /***** Put icon to show a figure *****/
      Fig_PutIconToShowFigure (Fig_RUBRICS);
     }
  }

/*****************************************************************************/
/********************** Put icon to create a new rubric **********************/
/*****************************************************************************/

static void Rub_PutIconToCreateNewRubric (const struct Rub_Rubrics *Rubrics)
  {
   Ico_PutContextualIconToAdd (ActFrmNewRub,NULL,
                               Rub_PutParsToCreateNewRubric,Rubrics);
  }

/*****************************************************************************/
/******************* Put parameters to create a new rubric *******************/
/*****************************************************************************/

static void Rub_PutParsToCreateNewRubric (const void *Rubrics)
  {
   if (Rubrics)
      Pag_PutParPagNum (Pag_RUBRICS,((struct Rub_Rubrics *) Rubrics)->ThisPage);
  }

/*****************************************************************************/
/***************** Put parameters to list students rubrics *******************/
/*****************************************************************************/

static void Rub_PutParsToListUsrsRubrics (__attribute__((unused)) const void *Args)
  {
   Grp_MyAllGrps_t MyAllGrps;

   MyAllGrps = Grp_GetParMyAllGrps ();
   Grp_PutParMyAllGrps (&MyAllGrps);
  }

/*****************************************************************************/
/****************************** Show one rubric ******************************/
/*****************************************************************************/

void Rub_SeeOneRubricStd (void)
  {
   Rub_SeeOneRubric (ActSeeOneRubStd);
  }

void Rub_SeeOneRubricTch (void)
  {
   Rub_SeeOneRubric (ActSeeOneRubTch);
  }

static void Rub_SeeOneRubric (Act_Action_t NextAction)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);

      /***** Get rubric data *****/
      Rub_GetRubricDataByCod (&Rubric);

      /***** Show rubric *****/
      Rub_ShowOnlyOneRubric (&Rubrics,&Rubric,NextAction);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);

   /***** Show rubrics again outside box *****/
   Rubrics.RubCod = Rubric.RubCod;
   Rub_ListAllRubrics (&Rubrics,NextAction);
  }

/*****************************************************************************/
/******************************* Show one rubric *****************************/
/*****************************************************************************/

void Rub_ShowOnlyOneRubric (struct Rub_Rubrics *Rubrics,
			    struct Rub_Rubric *Rubric,
			    Act_Action_t NextAction)
  {
   extern const char *Hlp_ASSESSMENT_Rubrics;
   extern const char *Txt_Rubric;
   struct Rub_Node *TOS = NULL;

   /***** Begin box *****/
   Rubrics->RubCod = Rubric->RubCod;
   Rubrics->RubInd = Rubric->RubInd;
   Box_BoxShadowBegin (Rubric->Title[0] ? Rubric->Title :
					  Txt_Rubric,
		       Rub_PutIconsViewingOneRubric,Rubrics,
		       Hlp_ASSESSMENT_Rubrics,Box_NOT_CLOSABLE);

      /***** Show main data of this rubric *****/
      Rub_ShowRubricMainData (Rubrics,Rubric,NextAction,
			      -1L,Lay_SHOWING_ONLY_ONE);

      /***** Check if rubric tree is correct *****/
      if (Rub_CheckIfRecursiveTree (Rubric->RubCod,&TOS) == Err_ERROR)
	 Err_RecursiveRubric ();

      /***** Write criteria of this rubric *****/
      RubCri_ListCriteriaForSeeing (Rubric->RubCod);

   /***** End box *****/
   Box_BoxEnd ();
  }

/*****************************************************************************/
/********* Show a pair of rows with the main data of a given rubric **********/
/*****************************************************************************/

static void Rub_ShowRubricMainData (struct Rub_Rubrics *Rubrics,
				    struct Rub_Rubric *Rubric,
				    Act_Action_t NextAction,
				    long SelectedRubCod,
				    Lay_ShowingOneOrSeveral_t ShowingOneOrSeveral)
  {
   extern const char *Txt_Number_of_criteria;
   Rub_ValueRange_t ValueRange;
   Lay_Highlight_t HighlightRow = Rubric->RubCod == SelectedRubCod ? Lay_HIGHLIGHT :
								     Lay_DONT_HIGHLIGHT;

   /***** Begin box and table *****/
   if (ShowingOneOrSeveral == Lay_SHOWING_ONLY_ONE)
      HTM_TABLE_BeginWidePadding (2);

   /***** Begin first row of this rubric *****/
   switch (ShowingOneOrSeveral)
     {
      case Lay_SHOWING_ONLY_ONE:
	 HTM_TR_Begin (NULL);
	 break;
      case Lay_SHOWING_SEVERAL:
      default:
	 HTM_TR_Begin ("class=\"%s\"",The_GetColorRowsHighlight (HighlightRow));
	 break;
     }

      /***** Icons related to this rubric *****/
      if (ShowingOneOrSeveral == Lay_SHOWING_SEVERAL)
	{
	 HTM_TD_Begin ("rowspan=\"2\" class=\"CONTEXT_COL\"");
	    Rubrics->RubCod = Rubric->RubCod;
	    Rubrics->RubInd = Rubric->RubInd;
	    Rub_PutIconsToRemEditOneRubric (Rubrics);
	 HTM_TD_End ();
	}

      /***** Rubric title and main data *****/
      HTM_TD_Begin ("colspan=\"2\" class=\"LT\"");

	 /* Rubric title */
	 Frm_BeginForm (NextAction);
	    Rub_PutPars (Rubrics);
	    HTM_BUTTON_Submit_Begin (Act_GetActTxt (ActSeeOneRubTch),NULL,
				     "class=\"LT BT_LINK ASG_TITLE_%s\"",
				     The_GetSuffix ());
	       HTM_Txt (Rubric->Title);
	    HTM_BUTTON_End ();
	 Frm_EndForm ();

	 /* Number of criteria */
	 HTM_DIV_Begin ("class=\"ASG_GRP_%s\"",The_GetSuffix ());
	    HTM_Txt (Txt_Number_of_criteria); HTM_Colon (); HTM_NBSP ();
	    HTM_Unsigned (Rub_DB_GetNumCriteriaInRubric (Rubric->RubCod));
	 HTM_DIV_End ();

	 /* Minimum and maximum values of rubric */
	 for (ValueRange  = (Rub_ValueRange_t) 0;
	      ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	      ValueRange++)
	   {
	    HTM_DIV_Begin ("class=\"ASG_GRP_%s\"",The_GetSuffix ());
	       HTM_Txt (*Rub_LabelValues[ValueRange]); HTM_Colon (); HTM_NBSP ();
	       HTM_DoubleFewDigits (Rubric->Values[ValueRange]);
	    HTM_DIV_End ();
	   }

      HTM_TD_End ();

   /***** End 1st row of this rubric *****/
   HTM_TR_End ();

   /***** Begin 2nd row of this rubric *****/
   switch (ShowingOneOrSeveral)
     {
      case Lay_SHOWING_ONLY_ONE:
	 HTM_TR_Begin (NULL);
	 break;
      case Lay_SHOWING_SEVERAL:
      default:
	 HTM_TR_Begin ("class=\"%s\"",The_GetColorRowsHighlight (HighlightRow));
	 break;
     }

      /***** Author of the rubric *****/
      HTM_TD_Begin ("class=\"LT\"");
         Rub_WriteAuthor (Rubric);
      HTM_TD_End ();

      /***** Text of the rubric *****/
      HTM_TD_Begin ("class=\"LT\"");
	 Str_ChangeFormat (Str_FROM_HTML,Str_TO_RIGOROUS_HTML,
			   Rubric->Txt,Cns_MAX_BYTES_TEXT,
			   Str_DONT_REMOVE_SPACES);
	 ALn_InsertLinks (Rubric->Txt,Cns_MAX_BYTES_TEXT,60);	// Insert links
	 HTM_DIV_Begin ("class=\"PAR DAT_%s\"",The_GetSuffix ());
	    HTM_Txt (Rubric->Txt);
	 HTM_DIV_End ();
      HTM_TD_End ();

   /***** End 2nd row of this rubric *****/
   HTM_TR_End ();

   /***** End table *****/
   switch (ShowingOneOrSeveral)
     {
      case Lay_SHOWING_ONLY_ONE:
	 HTM_TABLE_End ();
	 break;
      case Lay_SHOWING_SEVERAL:
      default:
	 The_ChangeRowColor ();
	 break;
     }
  }

/*****************************************************************************/
/*************** Put icons when viewing or editing one rubric ****************/
/*****************************************************************************/

static void Rub_PutIconsViewingOneRubric (const void *Rubrics)
  {
   if (Rubrics)
      Rub_PutIconsToRemEditOneRubric (Rubrics);
  }

static void Rub_PutIconsEditingOneRubric (const void *Rubrics)
  {
   if (Rubrics)
      /***** Icon to view rubric *****/
      Ico_PutContextualIconToView (ActSeeOneRubTch,NULL,Rub_PutPars,Rubrics);
  }

static void Rub_PutIconsToRemEditOneRubric (const struct Rub_Rubrics *Rubrics)
  {
   char *Anchor;

   if (Rub_CheckIfICanEditRubrics () == Usr_CAN)
     {
      /***** Build anchor string *****/
      Frm_SetAnchorStr (Rubrics->RubCod,&Anchor);

      /***** Icon to remove rubric *****/
      Ico_PutContextualIconToRemove (ActReqRemRub,NULL,Rub_PutPars,Rubrics);

      /***** Icon to edit rubric *****/
      Ico_PutContextualIconToEdit (ActEdiOneRub,NULL,Rub_PutPars,Rubrics);

      /***** Icon to move up the rubric *****/
      if (Rubrics->RubInd > 1)
	 Ico_PutContextualIconToMove (ActUp_Rub,Anchor,Rub_PutPars,Rubrics,
				      Mov_UP);
      else
	 Ico_PutIconMoveNotAllowed (Mov_UP);

      /***** Icon to move down the rubric *****/
      if (Rubrics->RubInd < Rubrics->MaxRubInd)
	 Ico_PutContextualIconToMove (ActDwnRub,Anchor,Rub_PutPars,Rubrics,
				      Mov_DOWN);
      else
	 Ico_PutIconMoveNotAllowed (Mov_DOWN);

      /***** Icon to get resource link *****/
      Ico_PutContextualIconToGetLink (ActReqLnkRub,NULL,Rub_PutPars,Rubrics);
     }
  }

/*****************************************************************************/
/*********************** Write the author of a rubric ************************/
/*****************************************************************************/

static void Rub_WriteAuthor (const struct Rub_Rubric *Rubric)
  {
   Usr_WriteAuthor1Line (Rubric->UsrCod,HidVis_VISIBL);
  }

/*****************************************************************************/
/*********************** Params used to edit a rubric ************************/
/*****************************************************************************/

void Rub_PutPars (const void *Rubrics)
  {
   if (Rubrics)
     {
      ParCod_PutPar (ParCod_Rub,((struct Rub_Rubrics *) Rubrics)->RubCod);
      Pag_PutParPagNum (Pag_RUBRICS,((struct Rub_Rubrics *) Rubrics)->ThisPage);
     }
  }

/*****************************************************************************/
/****************** Get parameters used to edit a rubric *********************/
/*****************************************************************************/

void Rub_GetPars (struct Rub_Rubrics *Rubrics,struct Rub_Rubric *Rubric,
		  Rub_CheckRubCod_t CheckRubCod)
  {
   long (*GetRubCod[Rub_NUM_CHECK_RUB_COD]) (ParCod_Param_t ParCode) =
     {
      [Rub_DONT_CHECK_RUB_COD] = ParCod_GetPar,
      [Rub_CHECK_RUB_COD     ] = ParCod_GetAndCheckPar,
     };

   /***** Get other parameters *****/
   Rubrics->ThisPage = Pag_GetParPagNum (Pag_RUBRICS);

   /***** Get rubric code *****/
   Rubrics->RubCod = Rubric->RubCod = GetRubCod[CheckRubCod] (ParCod_Rub);
  }

/*****************************************************************************/
/************************* Get list of all rubrics ***************************/
/*****************************************************************************/
// Txt is not retrieved from database

void Rub_GetListRubrics (struct Rub_Rubrics *Rubrics)
  {
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   unsigned NumRubric;

   /***** Free list of rubrics *****/
   if (Rubrics->LstReadStatus == Cac_VALID)
      Rub_FreeListRubrics (Rubrics);

   /***** Get list of rubrics from database *****/
   if ((Rubrics->Num = Rub_DB_GetListRubrics (&mysql_res))) // Rubrics found...
     {
      /***** Create list of rubrics *****/
      if ((Rubrics->Lst = malloc ((size_t) Rubrics->Num *
                                  sizeof (*Rubrics->Lst))) == NULL)
         Err_NotEnoughMemoryExit ();

      /***** Get the rubrics *****/
      for (NumRubric = 0;
	   NumRubric < Rubrics->Num;
	   NumRubric++)
        {
	 /* Get row */
	 row = mysql_fetch_row (mysql_res);

	 /* Get code of the rubric (row[0]) */
	 Rubrics->Lst[NumRubric] = Str_ConvertStrCodToLongCod (row[0]);
        }
     }

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);

   Rubrics->LstReadStatus = Cac_VALID;
  }

/*****************************************************************************/
/*********************** Get rubric data using its code **********************/
/*****************************************************************************/

void Rub_GetRubricDataByCod (struct Rub_Rubric *Rubric)
  {
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   Rub_ValueRange_t ValueRange;

   /***** Get data of rubric from database *****/
   switch (Rub_DB_GetRubricDataByCod (&mysql_res,Rubric->RubCod))
     {
      case Exi_EXISTS:
	 /* Get row */
	 row = mysql_fetch_row (mysql_res);
	 /*
	 row[0]: RubCod
	 row[1]: CrsCod
	 row[2]: UsrCod
	 row[3]: RubInd
	 row[4]: MinVal
	 row[5]: MaxVal
	 row[6]: Title
	 */
	 /* Get code of the rubric (row[0]), course (row[1] and author (row[2]) */
	 Rubric->RubCod = Str_ConvertStrCodToLongCod (row[0]);
	 Rubric->HieCod = Str_ConvertStrCodToLongCod (row[1]);
	 Rubric->UsrCod = Str_ConvertStrCodToLongCod (row[2]);

	 /* Get rubric index (row[3]) */
	 Rubric->RubInd = Str_ConvertStrToUnsigned (row[3]);

	 /* Get rubric minimum and maximum values (row[4], row[5]) *****/
	 for (ValueRange  = (Rub_ValueRange_t) 0;
	      ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	      ValueRange++)
	     if (Str_GetDoubleFromStr (row[4 + ValueRange],
				       &Rubric->Values[ValueRange]) == Err_ERROR)
		Rubric->Values[ValueRange] = 0.0;

	 /* Get the title of the rubric (row[6]) */
	 Str_Copy (Rubric->Title,row[6],sizeof (Rubric->Title) - 1);

	 /* Get rubric text */
	 Rub_DB_GetRubricTxt (Rubric);
	 break;
      case Exi_DOES_NOT_EXIST:
      default:
	 /***** Initialize to empty rubric *****/
	 Rubric->RubCod   = -1L;
	 Rubric->HieCod   = -1L;
	 Rubric->UsrCod   = -1L;
	 Rubric->RubInd   =  0;
	 for (ValueRange  = (Rub_ValueRange_t) 0;
	      ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	      ValueRange++)
	    Rubric->Values[ValueRange] = Rub_DefaultValues[ValueRange];
	 Rubric->Title[0] = '\0';
	 Rubric->Txt[0]   = '\0';
	 break;
     }

   /* Free structure that stores the query result */
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/*************************** Free list of rubrics ****************************/
/*****************************************************************************/

void Rub_FreeListRubrics (struct Rub_Rubrics *Rubrics)
  {
   if (Rubrics->LstReadStatus == Cac_VALID &&
       Rubrics->Lst)
     {
      /***** Free memory used by the list of rubrics *****/
      free (Rubrics->Lst);
      Rubrics->Lst           = NULL;
      Rubrics->Num           = 0;
      Rubrics->LstReadStatus = Cac_INVALID;
     }
  }

/*****************************************************************************/
/************** Ask for confirmation of removing of a rubric *****************/
/*****************************************************************************/

void Rub_ReqRemRubric (void)
  {
   extern const char *Txt_Do_you_really_want_to_remove_the_rubric_X;
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);

      /***** Get data of the rubric from database *****/
      Rub_GetRubricDataByCod (&Rubric);
      if (Rub_CheckIfICanEditRubrics () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Show button to remove rubric *****/
      Ale_ShowAlertRemove (ActRemRub,NULL,
			   Rub_PutPars,&Rubrics,
			   Txt_Do_you_really_want_to_remove_the_rubric_X,
			   Rubric.Title);

      /***** Show rubrics again *****/
      Rubrics.RubCod = Rubric.RubCod;
      Rub_ListAllRubrics (&Rubrics,ActSeeOneRubTch);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/****************************** Remove a rubric ******************************/
/*****************************************************************************/

void Rub_RemoveRubric (void)
  {
   extern const char *Txt_Rubric_X_removed;
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);

      /***** Get data of the rubric from database *****/
      Rub_GetRubricDataByCod (&Rubric);
      if (Rub_CheckIfICanEditRubrics () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Remove rubric from all tables *****/
      Rub_RemoveRubricFromAllTables (Rubric.RubCod);

      /***** Write message to show the change made *****/
      Ale_ShowAlert (Ale_SUCCESS,Txt_Rubric_X_removed,Rubric.Title);

      /***** Show rubrics again *****/
      Rubrics.RubCod = Rubric.RubCod;
      Rub_ListAllRubrics (&Rubrics,ActSeeOneRubTch);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/********************** Move up position of a rubric *************************/
/*****************************************************************************/

void Rub_MoveUpRubric (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   unsigned RubIndTop;
   unsigned RubIndBottom;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);

      /***** Get data of the rubric from database *****/
      Rub_GetRubricDataByCod (&Rubric);
      if (Rub_CheckIfICanEditRubrics () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Get rubric index *****/
      RubIndBottom = Rub_DB_GetRubIndFromRubCod (Rubric.RubCod);

      /***** Move up rubric *****/
      if (RubIndBottom > 1)
	{
	 /* Indexes of rubrics to be exchanged */
	 RubIndTop = Rub_DB_GetPrevRubricIndexInThisCrs (RubIndBottom);
	 if (RubIndTop == 0)
	    Err_WrongRubricIndexExit ();

	 /* Exchange rubrics */
	 Rub_ExchangeRubrics (RubIndTop,RubIndBottom);
	}
      else
	 Err_MovementNotAllowed ();

      /***** Show rubrics again *****/
      Rubrics.RubCod = Rubric.RubCod;
      Rub_ListAllRubrics (&Rubrics,ActSeeOneRubTch);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/********************** Move down position of a rubric ***********************/
/*****************************************************************************/

void Rub_MoveDownRubric (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   unsigned RubIndTop;
   unsigned RubIndBottom;

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_CHECK_RUB_COD);

      /***** Get data of the rubric from database *****/
      Rub_GetRubricDataByCod (&Rubric);
      if (Rub_CheckIfICanEditRubrics () == Usr_CAN_NOT)
	 Err_NoPermissionExit ();

      /***** Get rubric index *****/
      RubIndTop = Rub_DB_GetRubIndFromRubCod (Rubric.RubCod);

      /***** Get maximum rubric index in this course *****/
      Rubrics.MaxRubInd = Rub_DB_GetMaxRubricIndexInThisCrs ();

      /***** Move down rubric *****/
      if (RubIndTop < Rubrics.MaxRubInd)
	{
	 /* Indexes of rubrics to be exchanged */
	 RubIndBottom = Rub_DB_GetNextRubricIndexInThisCrs (RubIndTop);
	 if (RubIndBottom == 0)	// 0 means error reading from database
	    Err_WrongRubricIndexExit ();

	 /* Exchange rubrics */
	 Rub_ExchangeRubrics (RubIndTop,RubIndBottom);
	}
      else
	 Err_MovementNotAllowed ();

      /***** Show rubrics again *****/
      Rubrics.RubCod = Rubric.RubCod;
      Rub_ListAllRubrics (&Rubrics,ActSeeOneRubTch);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/******* Exchange the order of two consecutive rubrics in this course ********/
/*****************************************************************************/

static void Rub_ExchangeRubrics (unsigned RubIndTop,unsigned RubIndBottom)
  {
   long RubCodTop;
   long RubCodBottom;

   /***** Lock table to make the move atomic *****/
   Rub_DB_LockTableRubrics ();

   /***** Get rubric codes of the rubrics to be moved *****/
   RubCodTop    = Rub_DB_GetRubCodFromRubInd (RubIndTop   );
   RubCodBottom = Rub_DB_GetRubCodFromRubInd (RubIndBottom);

   /***** Exchange indexes of rubrics *****/
   /*
   Example:
   RubIndTop    = 1; RubCodTop    = 218
   RubIndBottom = 2; RubCodBottom = 220
                     Step 1              Step 2              Step 3
+--------+--------+ +--------+--------+ +--------+--------+ +--------+--------+
| RubInd | RubCod | | RubInd | RubCod | | RubInd | RubCod | | RubInd | RubCod |
+--------+--------+ +--------+--------+ +--------+--------+ +--------+--------+
|      1 |    218 |>|     -2 |    218 |>|     -2 |    218 |>|      2 |    218 |
|      2 |    220 | |      2 |    220 | |      1 |    220 | |      1 |    220 |
|      3 |    232 | |      3 |    232 | |      3 |    232 | |      3 |    232 |
+--------+--------+ +--------+--------+ +--------+--------+ +--------+--------+
   */
   /* Step 1: change temporarily top index to minus bottom index
              in order to not repeat unique index (CrsCod,RubInd) */
   Rub_DB_UpdateRubricIndex (-((long) RubIndBottom),RubCodTop   );

   /* Step 2: change bottom index to old top index  */
   Rub_DB_UpdateRubricIndex (  (long) RubIndTop    ,RubCodBottom);

   /* Step 3: change top index to old bottom index */
   Rub_DB_UpdateRubricIndex (  (long) RubIndBottom ,RubCodTop   );

   /***** Unlock table *****/
   DB_UnlockTables ();
  }

/*****************************************************************************/
/********************** Remove rubric from all tables ************************/
/*****************************************************************************/

static void Rub_RemoveRubricFromAllTables (long RubCod)
  {
   /***** Remove rubric criteria *****/
   Rub_DB_RemoveRubricCriteria (RubCod);

   /***** Remove rubric *****/
   Rub_DB_RemoveRubric (RubCod);
  }

/*****************************************************************************/
/********************** Remove all rubrics of a course ***********************/
/*****************************************************************************/

void Rub_RemoveCrsRubrics (long HieCod)
  {
   /***** Remove the criteria in rubrics *****/
   Rub_DB_RemoveCrsRubricCriteria (HieCod);

   /***** Remove the rubrics *****/
   Rub_DB_RemoveCrsRubrics (HieCod);
  }

/*****************************************************************************/
/*************** Request the creation or edition of a rubric *****************/
/*****************************************************************************/

void Rub_ReqCreatOrEditRubric (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;
   OldNew_OldNew_t OldNewRubric;

   /***** Check if I can edit rubrics *****/
   if (Rub_CheckIfICanEditRubrics () == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_DONT_CHECK_RUB_COD);
      // Rubrics.Criterion.RubCod = Rubric.RubCod;
      OldNewRubric = Rubric.RubCod > 0 ? OldNew_OLD :
					 OldNew_NEW;

      /***** Get rubric data from database *****/
      if (OldNewRubric == OldNew_OLD)
	 Rub_GetRubricDataByCod (&Rubric);

      /***** Put form to create/edit a rubric and show criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNewRubric);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

/*****************************************************************************/
/******************** Put forms to create/edit a rubric **********************/
/*****************************************************************************/

void Rub_PutFormsOneRubric (struct Rub_Rubrics *Rubrics,
			    struct Rub_Rubric *Rubric,
			    OldNew_OldNew_t OldNewRubric)
  {
   extern const char *Hlp_ASSESSMENT_Rubrics_new_rubric;
   extern const char *Hlp_ASSESSMENT_Rubrics_edit_rubric;
   extern const char *Txt_Rubric;
   static void (*FunctionToDrawIcons[OldNew_NUM_OLD_NEW]) (const void *Args) =
     {
      [OldNew_OLD] = Rub_PutIconsEditingOneRubric,
      [OldNew_NEW] = NULL,
     };
   static const char **HelpLink[OldNew_NUM_OLD_NEW] =
     {
      [OldNew_OLD] = &Hlp_ASSESSMENT_Rubrics_edit_rubric,
      [OldNew_NEW] = &Hlp_ASSESSMENT_Rubrics_new_rubric,
     };
   struct Rub_Node *TOS = NULL;

   /***** Begin box *****/
   Box_BoxShadowBegin (Rubric->Title[0] ? Rubric->Title :
					  Txt_Rubric,
		       FunctionToDrawIcons[OldNewRubric],Rubrics,
		       *HelpLink[OldNewRubric],Box_NOT_CLOSABLE);

      /***** Put form to create/edit a rubric *****/
      Rub_PutFormEditionRubric (Rubrics,Rubric,OldNewRubric);

      /***** Check if rubric tree is correct *****/
      if (Rub_CheckIfRecursiveTree (Rubric->RubCod,&TOS) == Err_ERROR)
	 Err_RecursiveRubric ();

      /***** Show list of criteria inside box *****/
      if (OldNewRubric == OldNew_OLD)
	 RubCri_ListCriteriaForEdition (Rubrics,Rubric);

   /***** End box ****/
   Box_BoxEnd ();

   /***** Show rubrics again outside box *****/
   Rubrics->RubCod = Rubric->RubCod;
   Rub_ListAllRubrics (Rubrics,ActSeeOneRubTch);
  }

/*****************************************************************************/
/******************** Put a form to create/edit a rubric *********************/
/*****************************************************************************/

static void Rub_PutFormEditionRubric (const struct Rub_Rubrics *Rubrics,
				      const struct Rub_Rubric *Rubric,
			              OldNew_OldNew_t OldNewRubric)
  {
   extern const char *Txt_Title;
   extern const char *Txt_Description;
   static struct
     {
      Act_Action_t Action;
      Btn_Button_t Button;
     } Forms[OldNew_NUM_OLD_NEW] =
     {
      [OldNew_OLD] = {ActChgRub,Btn_SAVE_CHANGES},
      [OldNew_NEW] = {ActNewRub,Btn_CREATE      }
     };
   Rub_ValueRange_t ValueRange;

   /***** Begin form *****/
   Frm_BeginForm (Forms[OldNewRubric].Action);
      Rub_PutPars (Rubrics);

      /***** Begin table *****/
      HTM_TABLE_BeginCenterPadding (2);

	 /***** Rubric title *****/
	 HTM_TR_Begin (NULL);

	    /* Label */
	    Frm_LabelColumn ("Frm_C1 RT","Title",Txt_Title);

	    /* Data */
	    HTM_TD_Begin ("class=\"Frm_C2 LT\"");
	       HTM_INPUT_TEXT ("Title",Rub_MAX_CHARS_TITLE,Rubric->Title,
			       HTM_REQUIRED,
			       "id=\"Title\" class=\"Frm_C2_INPUT INPUT_%s\"",
			       The_GetSuffix ());
	    HTM_TD_End ();

	 HTM_TR_End ();

	 /***** Minimum and maximum values of criterion *****/
	 for (ValueRange  = (Rub_ValueRange_t) 0;
	      ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	      ValueRange++)
	   {
	    HTM_TR_Begin (NULL);

	       /* Label */
	       Frm_LabelColumn ("Frm_C1 RT","Title",*Rub_LabelValues[ValueRange]);

	       /* Data */
	       HTM_TD_Begin ("class=\"Frm_C2 LT\"");
		  HTM_INPUT_FLOAT (Rub_ParValues[ValueRange],
				   -DBL_MAX,DBL_MAX,Rub_SCORE_STEP,
				   Rubric->Values[ValueRange],
				   HTM_REQUIRED,
				   " class=\"INPUT_FLOAT INPUT_%s\"",
				   The_GetSuffix ());
	       HTM_TD_End ();

	    HTM_TR_End ();
	   }

	 /***** Rubric text *****/
	 HTM_TR_Begin (NULL);

	    /* Label */
	    Frm_LabelColumn ("Frm_C1 RT","Txt",Txt_Description);

	    /* Data */
	    HTM_TD_Begin ("class=\"Frm_C2 LT\"");
	       HTM_TEXTAREA_Begin (HTM_NO_ATTR,
				   "id=\"Txt\" name=\"Txt\" rows=\"5\""
				   " class=\"Frm_C2_INPUT INPUT_%s\"",
				   The_GetSuffix ());
		  HTM_Txt (Rubric->Txt);
	       HTM_TEXTAREA_End ();
	    HTM_TD_End ();

	 HTM_TR_End ();

      /***** End table ****/
      HTM_TABLE_End ();

      /***** Send button *****/
      Btn_PutButton (Forms[OldNewRubric].Button,NULL);

   /***** End form *****/
   Frm_EndForm ();
  }

/*****************************************************************************/
/********************* Receive form to create a new rubric *******************/
/*****************************************************************************/

void Rub_ReceiveRubric (void)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_Rubric Rubric;
   struct RubCri_Criterion Criterion;
   OldNew_OldNew_t OldNewRubric;

   /***** Check if I can edit rubrics *****/
   if (Rub_CheckIfICanEditRubrics () == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Reset rubrics context *****/
   Rub_ResetRubrics (&Rubrics);
   RubCri_ResetCriterion (&Criterion);

   /***** Allocate memory for rubric *****/
   Rub_RubricConstructor (&Rubric);

      /***** Get parameters *****/
      Rub_GetPars (&Rubrics,&Rubric,Rub_DONT_CHECK_RUB_COD);
      // Rubrics.Criterion.RubCod = Rubric.RubCod;
      OldNewRubric = Rubric.RubCod > 0 ? OldNew_OLD :
					 OldNew_NEW;

      /***** Get all current rubric data from database *****/
      // Some data, not received from form,
      // are necessary to show rubric and criteria again
      if (OldNewRubric == OldNew_OLD)
	 Rub_GetRubricDataByCod (&Rubric);

      /***** Overwrite some rubric data with the data received from form *****/
      Rub_ReceiveRubricFieldsFromForm (&Rubric);
      if (Rub_CheckRubricFieldsReceivedFromForm (&Rubric) == Err_SUCCESS)
	 /***** Create a new rubric or update an existing one *****/
	 switch (OldNewRubric)
	   {
	    case OldNew_OLD:
	       Rub_UpdateRubric (&Rubric);	// Update rubric data in database
	       break;
	    case OldNew_NEW:
	    default:
	       Rub_CreateRubric (&Rubric);	// Add new rubric to database
	       Rubrics.RubCod = Rubric.RubCod;
	       OldNewRubric = OldNew_OLD;
	       break;
	   }

      /***** Show pending alerts */
      Ale_ShowAlerts (NULL);

      /***** Show current rubric and its criteria *****/
      Rub_PutFormsOneRubric (&Rubrics,&Rubric,OldNewRubric);

   /***** Free memory used for rubric *****/
   Rub_RubricDestructor (&Rubric);
  }

static void Rub_ReceiveRubricFieldsFromForm (struct Rub_Rubric *Rubric)
  {
   Rub_ValueRange_t ValueRange;
   char ValueStr[64];

   /***** Get rubric title *****/
   Par_GetParText ("Title",Rubric->Title,Rub_MAX_BYTES_TITLE);

   /***** Get minimum and maximum values of rubric *****/
   for (ValueRange  = (Rub_ValueRange_t) 0;
	ValueRange <= (Rub_ValueRange_t) (Rub_NUM_VALUES - 1);
	ValueRange++)
     {
      Par_GetParText (Rub_ParValues[ValueRange],ValueStr,sizeof (ValueStr) - 1);
      if (Str_GetDoubleFromStr (ValueStr,
				&Rubric->Values[ValueRange]) == Err_ERROR)
	 Rubric->Values[ValueRange] = 0.0;
     }

   /***** Get rubric text *****/
   Par_GetParHTML ("Txt",Rubric->Txt,Cns_MAX_BYTES_TEXT);	// Store in HTML format (not rigorous)
  }

static Err_SuccessOrError_t Rub_CheckRubricFieldsReceivedFromForm (const struct Rub_Rubric *Rubric)
  {
   extern const char *Txt_Already_existed_a_rubric_with_the_title_X;
   Err_SuccessOrError_t SuccessOrError = Err_SUCCESS;

   /***** Check if title is correct *****/
   if (Rubric->Title[0])	// If there's a rubric title
     {
      /* If title of rubric was in database... */
      if (Rub_DB_CheckIfSimilarRubricExists (Rubric) == Exi_EXISTS)
	{
	 SuccessOrError = Err_ERROR;
	 Ale_CreateAlert (Ale_WARNING,NULL,
			  Txt_Already_existed_a_rubric_with_the_title_X,
			  Rubric->Title);
	}
     }
   else				// If there is not a rubric title
     {
      SuccessOrError = Err_ERROR;
      Ale_CreateAlertYouMustSpecifyTheTitle ();
     }

   return SuccessOrError;
  }

/*****************************************************************************/
/**************************** Create a new rubric ****************************/
/*****************************************************************************/

static void Rub_CreateRubric (struct Rub_Rubric *Rubric)
  {
   unsigned MaxRubInd;

   /***** Get maximum rubric index *****/
   MaxRubInd = Rub_DB_GetMaxRubricIndexInThisCrs ();

   /***** Create a new rubric *****/
   Rubric->RubInd = MaxRubInd + 1;
   Rubric->RubCod = Rub_DB_CreateRubric (Rubric);
  }

/*****************************************************************************/
/************************* Update an existing rubric *************************/
/*****************************************************************************/

static void Rub_UpdateRubric (struct Rub_Rubric *Rubric)
  {
   Rub_DB_UpdateRubric (Rubric);
  }

/*****************************************************************************/
/********** Recursive function to compute the score of a criterion ***********/
/*****************************************************************************/
// Return Err_ERROR if rubric tree is recursive
/*                 Tree                                 Stack
                  _______                               ______
                 | Rub 1 |      TOS (Top Of Stack)____\|___5__|
                 |_______|                            /|_Prev_|
                    /|\                              _____/
                   / | \                            /   ______
                  /  |  \                           \_\|___4__|
                 /   |   \                            /|_Prev_|
                / ___|___ \                          _____/
               / | Rub 2 | \                        /   ______
     Handwritten |_______| Handwritten              \_\|___2__|
                    /|\                               /|_Prev_|
                   / | \                             _____/
                  /  |  \                           /   ______
                 /   |   \                          \_\|___1__|
                /    |    \                           /|_NULL_|
        _______/     |     \_______
       | Rub 3 |     |     | Rub 4 |
       |_______|Handwritten|_______|
            /                 /|\
           /                 / | \
          /                 /  |  \
         /                 /   |   \
        /                 / ___|___ \
       /                 / | Rub 5 | \
Handwritten    Handwritten |_______| Handwritten
                              /|\
                             / | \
                            /  |  \
                           /   |   \
                          /    |    \
                         /     |     \
              Handwritten Handwritten Handwritten
*/
static Err_SuccessOrError_t Rub_CheckIfRecursiveTree (long RubCod,struct Rub_Node **TOS)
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

   /***** Check that rubric is not yet in the stack *****/
   RecursiveTree = SuccessOrError[Rub_FindRubCodInStack (*TOS,RubCod)];

   if (RecursiveTree == Err_SUCCESS)
     {
      /***** Push rubric code in stack *****/
      Rub_PushRubCod (TOS,RubCod);

	 /***** For each criteria in this rubric... *****/
	 NumCriteria = Rub_DB_GetCriteria (&mysql_res,RubCod);
	 for (NumCriterion = 0;
	      NumCriterion < NumCriteria;
	      NumCriterion++)
	   {
	    /* Get criterion data */
	    RubCri_GetCriterionDataFromRow (mysql_res,&Criterion);

	    if (Criterion.Link.Type == Rsc_RUBRIC)
	       if (Rub_CheckIfRecursiveTree (Criterion.Link.Cod,TOS) == Err_ERROR)
		 {
		  RecursiveTree = Err_ERROR;
		  break;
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
/********************** Push/pop rubric code in stack ************************/
/*****************************************************************************/

void Rub_PushRubCod (struct Rub_Node **TOS,long RubCod)
  {
   struct Rub_Node *Node;

   /***** Save current top of stack *****/
   Node = *TOS;

   /***** Create top of stack node *****/
   if ((*TOS = malloc (sizeof (struct Rub_Node))) == NULL)
      Err_NotEnoughMemoryExit ();
   (*TOS)->RubCod = RubCod;
   (*TOS)->Prev = Node;		// Link to previous top of stack
  }

void Rub_PopRubCod (struct Rub_Node **TOS)
  {
   struct Rub_Node *Node;

   if (*TOS)
     {
      /***** Save current top of stack *****/
      Node = (*TOS)->Prev;

      /***** Free current top of stack node *****/
      free (*TOS);

      /***** Assign new top of stack *****/
      *TOS = Node;
     }
  }

/*****************************************************************************/
/************************ Find rubric code in stack **************************/
/*****************************************************************************/
// Return Exi_EXISTS if found

Exi_Exist_t Rub_FindRubCodInStack (const struct Rub_Node *TOS,long RubCod)
  {
   for (; TOS; TOS = TOS->Prev)
      if (TOS->RubCod == RubCod)
	 return Exi_EXISTS;

   return Exi_DOES_NOT_EXIST;
  }

/*****************************************************************************/
/********************* Request listing rubrics of users **********************/
/*****************************************************************************/

void Rub_SelectUsrsToSeeGrades (void)
  {
   Rub_PutFormToSelectUsrsToSeeRubricBasedGrades (NULL);
  }

static void Rub_PutFormToSelectUsrsToSeeRubricBasedGrades (__attribute__((unused)) void *Args)
  {
   extern const char *Hlp_USERS_Attendance_attendance_list;
   extern const char *Txt_Rubric_based_grading;
   struct Rub_Rubrics Rubrics;

   /***** Reset rubrics *****/
   Rub_ResetRubrics (&Rubrics);

   /***** List users to select some of them *****/
   Usr_PutFormToSelectUsrsToGoToAct (&Gbl.Usrs.Selected,
				     ActSeeUsrGra,NULL,NULL,
				     Txt_Rubric_based_grading,
				     Rub_PutIconsSelectUsrs,&Rubrics,
				     Hlp_USERS_Attendance_attendance_list,
				     Btn_CONTINUE,
				     Frm_DONT_PUT_FORM);	// Do not put form with date range
  }

/*****************************************************************************/
/******************* Rubric-based grades of selected users *******************/
/*****************************************************************************/

void Rub_SeeRubricBasedGradesInPrj (void)
  {
   /***** Show again the project *****/
   Brw_ShowFileBrowsers ();
  }

void Rub_SeeUsrsRubricBasedGrades (void)
  {
   Rub_GetUsrsAndListOrPrintRubricsCrs (Vie_VIEW_SEL_USR);
  }

void Rub_PrnUsrsRubricBasedGrades (void)
  {
   Rub_GetUsrsAndListOrPrintRubricsCrs (Vie_PRNT_SEL_USR);
  }

static void Rub_GetUsrsAndListOrPrintRubricsCrs (Vie_UsrsViewType_t UsrsViewType)
  {
   Usr_GetSelectedUsrsAndGoToAct (&Gbl.Usrs.Selected,
				  Rub_ViewOrPrintUsrsRubricBasedGrades,&UsrsViewType,
                                  Rub_PutFormToSelectUsrsToSeeRubricBasedGrades,NULL);
  }

static void Rub_ViewOrPrintUsrsRubricBasedGrades (void *UsrsViewType)
  {
   extern const char *Hlp_ASSESSMENT_Rubrics;
   extern const char *Txt_Rubric_based_grading;
   struct Rub_Rubrics Rubrics;
   struct Usr_ListUsrCods ListCods;
   struct Rub_ListRubCods LstRubsSel;
   struct Rub_Settings Settings;

   switch (*((Vie_UsrsViewType_t *) UsrsViewType))
     {
      case Vie_VIEW_SEL_USR:
      case Vie_PRNT_SEL_USR:
	 /***** Reset rubrics *****/
	 Rub_ResetRubrics (&Rubrics);

	 /***** Get parameters *****/
	 /* Get list of groups selected */
	 Grp_GetParCodsSeveralGrpsToShowUsrs ();

	 /***** Count number of valid users in list of encrypted user codes *****/
	 ListCods.NumUsrs = Usr_CountNumUsrsInListOfSelectedEncryptedUsrCods (&Gbl.Usrs.Selected);

	 if (ListCods.NumUsrs)
	   {
	    /***** Get list of rubrics *****/
	    Rub_GetListRubrics (&Rubrics);

	    /***** Get list of students selected to show their rubrics *****/
	    Usr_GetListSelectedUsrCods (&Gbl.Usrs.Selected,&ListCods);

	    /***** Begin box *****/
	    switch (*((Vie_UsrsViewType_t *) UsrsViewType))
	      {
	       case Vie_VIEW_SEL_USR:
		  Box_BoxBegin (Txt_Rubric_based_grading,
				Rub_PutIconsUsrsRubricBasedGrades,NULL,
				Hlp_ASSESSMENT_Rubrics,Box_NOT_CLOSABLE);
		  break;
	       case Vie_PRNT_SEL_USR:
		  Box_BoxBegin (Txt_Rubric_based_grading,NULL,NULL,
				NULL,Box_NOT_CLOSABLE);
		  break;
	       default:
		  Err_WrongTypeExit ();
	      }

	       /***** Get list of my selected rubrics in this course *****/
	       Rub_GetListMyRubCods (&Rubrics,&LstRubsSel);

		  /***** Put selector of rubrics *****/
		  Rub_PutSelectorMyRubrics (&Rubrics,&LstRubsSel,
					    *((Vie_UsrsViewType_t *) UsrsViewType),
					    ActSeeUsrGra,NULL,NULL);

		  /***** Begin section with user list *****/
		  HTM_SECTION_Begin (Usr_USER_LIST_SECTION_ID);

		     /***** Settings *****/
		     Rub_GetDisplaySettings (&Settings);
		     if (*((Vie_UsrsViewType_t *) UsrsViewType) == Vie_VIEW_SEL_USR)
			Rub_PutFormsDisplaySettings (ActSeeUsrGra,NULL,NULL,&Settings);

		     /***** Show table with rubrics for every student in list *****/
		     Rub_UsrsRubricBasedGradesTable (&Rubrics,&LstRubsSel,
						     *((Vie_UsrsViewType_t *) UsrsViewType),
						     ActChgScoCriRub,NULL,NULL,
						     &Settings,&ListCods);
		  /***** End section with user list *****/
		  HTM_SECTION_End ();

	       /***** Free list of my selected rubric codes in this course *****/
	       Rub_FreeListMyRubCods (&LstRubsSel);

	    /***** End box *****/
	    Box_BoxEnd ();

	    /***** Free list of user codes *****/
	    Usr_FreeListSelectedUsrCods (&ListCods);
	   }

	 /***** Free list of groups selected *****/
	 Grp_FreeListCodSelectedGrps ();
	 break;
      default:
	 Err_WrongTypeExit ();
	 break;
     }
  }

/*****************************************************************************/
/*************************** My rubric-based grades **************************/
/*****************************************************************************/

void Rub_SeeMyRubricBasedGrades (void)
  {
   Rub_ViewOrPrintMyRubricBasedGrades (Vie_VIEW_ONLY_ME);
  }

void Rub_PrnMyRubricBasedGrades (void)
  {
   Rub_ViewOrPrintMyRubricBasedGrades (Vie_PRNT_ONLY_ME);
  }

static void Rub_ViewOrPrintMyRubricBasedGrades (Vie_UsrsViewType_t UsrsViewType)
  {
   extern const char *Hlp_ASSESSMENT_Rubrics;
   extern const char *Txt_Rubric_based_grading;
   struct Rub_Rubrics Rubrics;
   struct Rub_ListRubCods LstRubsSel;
   struct Rub_Settings Settings;

   switch (UsrsViewType)
     {
      case Vie_VIEW_ONLY_ME:
      case Vie_PRNT_ONLY_ME:
	 /***** Reset rubrics *****/
	 Rub_ResetRubrics (&Rubrics);

	 /***** Get list of rubrics *****/
	 Rub_GetListRubrics (&Rubrics);

	 /***** Begin box *****/
	 switch (UsrsViewType)
	   {
	    case Vie_VIEW_ONLY_ME:
	       Box_BoxBegin (Txt_Rubric_based_grading,
			     Rub_PutIconsMyRubricBasedGrades,NULL,
			     Hlp_ASSESSMENT_Rubrics,Box_NOT_CLOSABLE);
	       break;
	    case Vie_PRNT_ONLY_ME:
	       Box_BoxBegin (Txt_Rubric_based_grading,NULL,NULL,
			     NULL,Box_NOT_CLOSABLE);
	       break;
	    default:
	       Err_WrongTypeExit ();
	   }

	    /***** Get list of my selected rubrics in this course *****/
	    Rub_GetListMyRubCods (&Rubrics,&LstRubsSel);

	       /***** Put selector of rubrics *****/
	       Rub_PutSelectorMyRubrics (&Rubrics,&LstRubsSel,
					 UsrsViewType,
					 ActSeeMyGra,NULL,NULL);

	       /***** Begin section *****/
	       HTM_SECTION_Begin (Usr_USER_LIST_SECTION_ID);

		  /***** Settings *****/
		  Rub_GetDisplaySettings (&Settings);
		  if (UsrsViewType == Vie_VIEW_ONLY_ME)
		     Rub_PutFormsDisplaySettings (ActSeeMyGra,NULL,NULL,&Settings);

		  /***** Show table with my rubric-based grades *****/
		  Rub_MyRubricBasedGradesTable (&Rubrics,&LstRubsSel,
						UsrsViewType,&Settings);

	       /***** End section *****/
	       HTM_SECTION_End ();

	    /***** Free list of my selected rubric codes in this course *****/
	    Rub_FreeListMyRubCods (&LstRubsSel);

	 /***** End box *****/
	 Box_BoxEnd ();
	 break;
      default:
	 Err_WrongTypeExit ();
	 break;
     }
  }

/*****************************************************************************/
/************** Get list of my selected rubrics in this course ***************/
/*****************************************************************************/

void Rub_GetListMyRubCods (const struct Rub_Rubrics *Rubrics,
			   struct Rub_ListRubCods *LstRubsSel)
  {
   /***** Reset list *****/
   LstRubsSel->RubCods = NULL;
   LstRubsSel->NumRubs = 0;

   /***** Get list from form *****/
   Rub_GetParCodsSeveralRubs (Rubrics,LstRubsSel);
   if (LstRubsSel->NumRubs)	// List got from form
     {
      /***** Update my selection in database *****/
      Rub_DB_RemoveMyRubCodsInThisCrs ();
      Rub_DB_InsertMyRubCodsInThisCrs (LstRubsSel);
     }
   else
      /***** Get list from database *****/
      Rub_GetMyRubCodsInThisCrsFromDB (LstRubsSel);
  }

/*****************************************************************************/
/*********** Get parameter with my selected rubrics in this course ***********/
/*****************************************************************************/

static void Rub_GetParCodsSeveralRubs (const struct Rub_Rubrics *Rubrics,
				       struct Rub_ListRubCods *LstRubsSel)
  {
   char *ParLstRubCods;
   const char *Ptr;
   char LongStr[Cns_MAX_DIGITS_LONG + 1];
   unsigned NumRub;
   unsigned long MaxSizeLstRubCods;

   if (Rubrics->Num)	// If course has rubrics
     {
      MaxSizeLstRubCods = ((Cns_MAX_DIGITS_LONG + 1) * Rubrics->Num) - 1;

      /***** Allocate memory for the list of rubric codes selected *****/
      if ((ParLstRubCods = malloc (MaxSizeLstRubCods + 1)) == NULL)
	 Err_NotEnoughMemoryExit ();

      /***** Get parameter with list of selected rubrics *****/
      Par_GetParMultiToText ("RubCods",ParLstRubCods,MaxSizeLstRubCods);

      if (ParLstRubCods[0])
	{
	 /***** Count number of selected rubrics *****/
	 for (Ptr = ParLstRubCods, NumRub = 0;
	      *Ptr;
	      NumRub++)
	    Par_GetNextStrUntilSeparParMult (&Ptr,LongStr,Cns_MAX_DIGITS_LONG);
	 LstRubsSel->NumRubs = NumRub;

	 /***** If I have selected any rubric... *****/
	 if (LstRubsSel->NumRubs)
	   {
	    /***** ...create a list of selected rubrics *****/
	    if ((LstRubsSel->RubCods = calloc ((size_t) LstRubsSel->NumRubs,
	                                       sizeof (*LstRubsSel->RubCods))) == NULL)
	       Err_NotEnoughMemoryExit ();
	    for (Ptr = ParLstRubCods, NumRub = 0;
		 *Ptr;
		 NumRub++)
	      {
	       Par_GetNextStrUntilSeparParMult (&Ptr,LongStr,Cns_MAX_DIGITS_LONG);
	       LstRubsSel->RubCods[NumRub] = Str_ConvertStrCodToLongCod (LongStr);
	      }
	   }
	}

      /***** Free memory used for the list of rubrics *****/
      free (ParLstRubCods);
     }
  }

/*****************************************************************************/
/************ Get my selected rubrics in this course from database ***********/
/*****************************************************************************/

static void Rub_GetMyRubCodsInThisCrsFromDB (struct Rub_ListRubCods *LstRubsSel)
  {
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   unsigned NumRub;

   /***** Get my selected rubrics in current course from database *****/
   LstRubsSel->NumRubs = Rub_DB_GetMyRubCodsInThisCrs (&mysql_res);

   /***** If I have selected any rubric... *****/
   if (LstRubsSel->NumRubs)
     {
      /***** ...create a list of selected rubrics *****/
      if ((LstRubsSel->RubCods = calloc ((size_t) LstRubsSel->NumRubs,
					 sizeof (*LstRubsSel->RubCods))) == NULL)
	 Err_NotEnoughMemoryExit ();

      /***** Get rubric codes *****/
      for (NumRub = 0;
	   NumRub < LstRubsSel->NumRubs;
	   NumRub++)
	{
	 /* Get next rubric */
	 row = mysql_fetch_row (mysql_res);

	 /* Get rubric code (row[0]) */
	 if ((LstRubsSel->RubCods[NumRub] = Str_ConvertStrCodToLongCod (row[0])) < 0)
	    Err_WrongRubricExit ();
	}
     }

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/***************** Selector of my rubrics in this course *********************/
/*****************************************************************************/

void Rub_PutSelectorMyRubrics (const struct Rub_Rubrics *Rubrics,
			       const struct Rub_ListRubCods *LstRubsSel,
			       Vie_UsrsViewType_t UsrsViewType,
			       Act_Action_t NextAction,
			       void (*FuncPars) (const void *Args),const void *Args)
  {
   extern const char *Txt_Visible_rubrics;
   extern const char *Txt_Update_rubrics;
   struct Rub_Rubric Rubric;
   unsigned NumRubric;
   HTM_Attributes_t AttributesChecked;
   HTM_Attributes_t AttributesDisabled[Vie_NUM_USRS_VIEW_TYPES] =
     {
      [Vie_VIEW_ONLY_ME] = HTM_NO_ATTR,		// View only me
      [Vie_VIEW_SEL_USR] = HTM_NO_ATTR,		// View selected users
      [Vie_PRNT_ONLY_ME] = HTM_DISABLED,	// Print only me
      [Vie_PRNT_SEL_USR] = HTM_DISABLED,	// Print selected users
     };

   /***** Begin box *****/
   Box_BoxBegin (Txt_Visible_rubrics,NULL,NULL,NULL,Box_CLOSABLE);

      /***** Begin form *****/
      Frm_BeginFormAnchor (NextAction,Usr_USER_LIST_SECTION_ID);
	 if (FuncPars)
	    FuncPars (Args);

	 /***** Begin list *****/
	 HTM_UL_Begin ("class=\"LIST_LEFT\"");

	    /***** Display the list of rubrics to select several of them *****/
	    for (NumRubric = 0;
		 NumRubric < Rubrics->Num;
		 NumRubric++)
	      {
	       /***** Allocate memory for rubric *****/
	       Rub_RubricConstructor (&Rubric);

		  /***** Get rubric data *****/
		  Rubric.RubCod = Rubrics->Lst[NumRubric];
		  Rub_GetRubricDataByCod (&Rubric);

		  /***** Show checkbox and title of this rubric *****/
		  AttributesChecked = Rub_Checked (LstRubsSel,Rubric.RubCod);
		  if (AttributesChecked == HTM_CHECKED)
		     HTM_LI_Begin ("class=\"DAT_%s BG_HIGHLIGHT\"",
				   The_GetSuffix ());
		  else
		     HTM_LI_Begin ("class=\"DAT_%s\"",The_GetSuffix ());
		  HTM_LABEL_Begin (NULL);
		     HTM_INPUT_CHECKBOX ("RubCods",
					 AttributesChecked |
					 AttributesDisabled[UsrsViewType],
					 "value=\"%ld\"",Rubric.RubCod);
		     HTM_Txt (Rubric.Title);
		  HTM_LABEL_End ();
		  HTM_LI_End ();

	       /***** Free memory used for rubric *****/
	       Rub_RubricDestructor (&Rubric);
	      }

	 /***** End list *****/
	 HTM_UL_End ();

	 /***** Put link to refresh *****/
	 Lay_WriteLinkToUpdate (Txt_Update_rubrics,NULL);

      /***** End form *****/
      Frm_EndForm ();

   /***** End box *****/
   Box_BoxEnd ();
  }

/*****************************************************************************/
/******* The checkbox associated to a given rubric should be checked? ********/
/*****************************************************************************/

static HTM_Attributes_t Rub_Checked (const struct Rub_ListRubCods *LstRubsSel,
				     long RubCod)
  {
   unsigned NumRubSel;

   if (!LstRubsSel->NumRubs)	// If no rubric checked ==> check all
      return HTM_CHECKED;

   for (NumRubSel = 0;
	NumRubSel < LstRubsSel->NumRubs;
	NumRubSel++)
      if (LstRubsSel->RubCods[NumRubSel] == RubCod)
	 return HTM_CHECKED;

   return HTM_NO_ATTR;
  }

/*****************************************************************************/
/**** Free memory used for the list of my selected rubrics in this course ****/
/*****************************************************************************/

void Rub_FreeListMyRubCods (struct Rub_ListRubCods *LstRubsSel)
  {
   if (LstRubsSel->RubCods)
     {
      free (LstRubsSel->RubCods);
      LstRubsSel->RubCods = NULL;
      LstRubsSel->NumRubs = 0;
     }
  }

/*****************************************************************************/
/*************************** Get display settings ****************************/
/*****************************************************************************/

void Rub_GetDisplaySettings (struct Rub_Settings *Settings)
  {
   Settings->DisplayPhotos  = Set_GetAndUpdatePrefAboutDisplayPhotos ();
   Settings->DisplayLimCrit = Set_GetAndUpdatePrefAboutDisplaySettingInRubrics ("DisplayLimCrit","DisplayLimCrit");
   Settings->DisplayWeights = Set_GetAndUpdatePrefAboutDisplaySettingInRubrics ("DisplayWeights","DisplayWeights");
  }

/*****************************************************************************/
/********************** Forms to change display settings *********************/
/*****************************************************************************/

void Rub_PutFormsDisplaySettings (Act_Action_t NextAction,
				  void (*FuncPars) (const void *Args),const void *Args,
				  const struct Rub_Settings *Settings)
  {
   Set_BeginSettingsHead ();
      Set_FormDisplayPhotos (NextAction,FuncPars,Args,
			     Settings->DisplayPhotos,NULL);
      Set_FormDisplayRubLimits (NextAction,FuncPars,Args,
			        Settings->DisplayLimCrit);
      Set_FormDisplayRubWeights (NextAction,FuncPars,Args,
				 Settings->DisplayWeights);
   Set_EndSettingsHead ();
  }

/*****************************************************************************/
/******** Show table with rubric-based grades for every user in list *********/
/*****************************************************************************/

void Rub_UsrsRubricBasedGradesTable (struct Rub_Rubrics *Rubrics,
				     struct Rub_ListRubCods *LstRubsSel,
				     Vie_UsrsViewType_t UsrsViewType,
				     Act_Action_t NextAction,
				     void (*FuncPars) (const void *Args),const void *Args,
				     const struct Rub_Settings *Settings,
				     const struct Usr_ListUsrCods *ListCods)
  {
   struct Usr_Data UsrDat;
   unsigned NumUsr;

   /***** Initialize structure with user's data *****/
   Usr_UsrDataConstructor (&UsrDat);

      /***** Begin table *****/
      HTM_TABLE_Begin ("TBL_SCROLL");

	 /***** Heading row *****/
	 Rub_WriteRubricsTableHead (Rubrics,LstRubsSel,
				    ActSeeOneRubTch,Settings->DisplayPhotos);

	 /***** List the users *****/
	 for (NumUsr = 0;
	      NumUsr < ListCods->NumUsrs;
	      NumUsr++)
	   {
	    /* Get user data from database */
	    UsrDat.UsrCod = ListCods->Lst[NumUsr];
	    if (Usr_ChkUsrCodAndGetAllUsrDataFromUsrCod (&UsrDat,
							 Usr_DONT_GET_PREFS,
							 Usr_DONT_GET_ROLE_IN_CRS) == Exi_EXISTS)
	       if (Usr_CheckIfICanViewOthUsrItemsInThisCrs (&UsrDat) == Usr_CAN)
		 {
		  /* Get if student has accepted enrolment in current course */
		  UsrDat.Accepted = Enr_CheckIfUsrHasAcceptedInThisCrs (&UsrDat);

		  /* Write table row of a table with the rubric-based grading */
		  Rub_WriteRowUsrTableRubrics (Rubrics,LstRubsSel,UsrsViewType,
					       NextAction,FuncPars,Args,
					       NumUsr,&UsrDat,Settings);
		 }
	    }

      /***** End table *****/
      HTM_TABLE_End ();

   /***** Free memory used for user's data *****/
   Usr_UsrDataDestructor (&UsrDat);
  }

/*****************************************************************************/
/******** Show table with rubric-based grades for every user in list *********/
/*****************************************************************************/

void Rub_MyRubricBasedGradesTable (struct Rub_Rubrics *Rubrics,
				   struct Rub_ListRubCods *LstRubsSel,
				   Vie_UsrsViewType_t UsrsViewType,
				   const struct Rub_Settings *Settings)
  {
   /***** Begin table *****/
   HTM_TABLE_Begin ("TBL_SCROLL");

      /***** Heading row *****/
      Rub_WriteRubricsTableHead (Rubrics,LstRubsSel,
				 ActSeeOneRubStd,Settings->DisplayPhotos);

      /***** Write table row of a table with the rubric-based grading *****/
      Rub_WriteRowUsrTableRubrics (Rubrics,LstRubsSel,UsrsViewType,
				   ActUnk,NULL,NULL,	// No action to update score
				   1,&Gbl.Usrs.Me.UsrDat,Settings);

   /***** End table *****/
   HTM_TABLE_End ();
  }

/*****************************************************************************/
/******* Write table heading for listing of students in rubrics table ********/
/*****************************************************************************/

static void Rub_WriteRubricsTableHead (struct Rub_Rubrics *Rubrics,
				       const struct Rub_ListRubCods *LstRubsSel,
				       Act_Action_t NextAction,
				       Lay_Display_t DisplayPhotos)
  {
   extern const char *Txt_ROLES_SINGUL_Abc[Rol_NUM_ROLES][Usr_NUM_SEXS];
   unsigned NumRubric;
   struct Rub_Rubric Rubric;

   HTM_TR_Begin (NULL);

      HTM_TH_Span (Txt_ROLES_SINGUL_Abc[Rol_USR][Usr_SEX_UNKNOWN],HTM_HEAD_LEFT,
	           1,Rub_ColSpan[DisplayPhotos],"LINE_LEFT LINE_TOP LINE_RIGHT LINE_BOTTOM");

      /***** Write all rubrics *****/
      for (NumRubric = 0;
	   NumRubric < Rubrics->Num;
	   NumRubric++)
	 if (Rub_Checked (LstRubsSel,Rubrics->Lst[NumRubric]) == HTM_CHECKED)
	   {
	    /***** Allocate memory for rubric *****/
	    Rub_RubricConstructor (&Rubric);

	       /***** Get rubric data *****/
	       Rubric.RubCod = Rubrics->Lst[NumRubric];
	       Rub_GetRubricDataByCod (&Rubric);

	       /***** Put link to this rubric *****/
	       HTM_TH_Span_Begin (HTM_HEAD_RIGHT,1,1,"LINE_TOP LINE_RIGHT LINE_BOTTOM");
		  Rub_PutLinkRubric (&Rubric,NextAction);
	       HTM_TH_End ();

	    /***** Free memory used for rubric *****/
	    Rub_RubricDestructor (&Rubric);
	   }

   HTM_TR_End ();
  }

/*****************************************************************************/
/***************** Put link to view an attendance event **********************/
/*****************************************************************************/

static void Rub_PutLinkRubric (const struct Rub_Rubric *Rubric,
			       Act_Action_t NextAction)
  {
   /***** Begin form *****/
   Frm_BeginForm (NextAction);
      ParCod_PutPar (ParCod_Rub,Rubric->RubCod);

      /***** Link to view rubric *****/
      HTM_BUTTON_Submit_Begin (Rubric->Txt,NULL,"class=\"LT BT_LINK\"");
	 HTM_Txt (Rubric->Title);
      HTM_BUTTON_End ();

   /***** End form *****/
   Frm_EndForm ();
  }

/*****************************************************************************/
/******* Write a row of a table with the rubric-based grading of a user ******/
/*****************************************************************************/

static void Rub_WriteRowUsrTableRubrics (struct Rub_Rubrics *Rubrics,
					 struct Rub_ListRubCods *LstRubsSel,
					 Vie_UsrsViewType_t UsrsViewType,
					 Act_Action_t NextAction,
					 void (*FuncPars) (const void *Args),const void *Args,
					 unsigned NumUsr,struct Usr_Data *UsrDat,
					 const struct Rub_Settings *Settings)
  {
   extern const char *Usr_ClassNum[Usr_NUM_ACCEPTED];
   extern const char *Usr_ClassData[Usr_NUM_ACCEPTED];
   static const char *ClassPhoto[PhoSha_NUM_SHAPES] =
     {
      [PhoSha_SHAPE_CIRCLE   ] = "PHOTOC21x28",
      [PhoSha_SHAPE_ELLIPSE  ] = "PHOTOE21x28",
      [PhoSha_SHAPE_OVAL     ] = "PHOTOO21x28",
      [PhoSha_SHAPE_RECTANGLE] = "PHOTOR21x28",
     };
   char *Anchor;
   unsigned NumRubric;
   struct Rub_Rubric Rubric;
   Lay_Display_t DisplayRubric;
   struct Rub_Node *TOS = NULL;
   Err_SuccessOrError_t RecursiveTree;
   Lay_Highlight_t HighlightRow = UsrDat->UsrCod == Gbl.Usrs.Other.UsrDat.UsrCod ? Lay_HIGHLIGHT :
										   Lay_DONT_HIGHLIGHT;

   /***** Build anchor string *****/
   if (asprintf (&Anchor,"cod_%s",UsrDat->EnUsrCod) < 0)
      Err_NotEnoughMemoryExit ();

   /***** Write row for this user *****/
   HTM_TR_Begin ("id=\"%s\" class=\"CT %s\"",
		 Anchor,The_GetColorRowsHighlight (HighlightRow));

      /***** Write number of user in the list *****/
      HTM_TD_Begin ("class=\"RM %s_%s LINE_LEFT LINE_BOTTOM\"",
		    Usr_ClassNum[UsrDat->Accepted],The_GetSuffix ());
	 HTM_Unsigned (NumUsr + 1);
      HTM_TD_End ();

      /***** Show user's photo *****/
      if (Settings->DisplayPhotos == Lay_DISPLAY)
	{
	 HTM_TD_Begin ("class=\"LM LINE_BOTTOM\"");
	    Pho_DisplayUsrPhotoIfAllowed (UsrDat,
	                               ClassPhoto[Gbl.Prefs.PhotoShape],Pho_ZOOM);
	 HTM_TD_End ();
	}

      /***** Write user's ID ******/
      HTM_TD_Begin ("class=\"LM %s_%s LINE_BOTTOM\"",
		    Usr_ClassData[UsrDat->Accepted],The_GetSuffix ());
	 ID__WriteUsrIDs (UsrDat,NULL);
      HTM_TD_End ();

      /***** Write user's name *****/
      HTM_TD_Begin ("class=\"LM %s_%s LINE_BOTTOM LINE_RIGHT\"",
		    Usr_ClassData[UsrDat->Accepted],The_GetSuffix ());
	 HTM_Txt (UsrDat->Surname1);
	 if (UsrDat->Surname2[0])
	   {
	    HTM_SP ();
	    HTM_Txt (UsrDat->Surname2);
	   }
	 HTM_Comma ();
	 HTM_SP ();
	 HTM_Txt (UsrDat->FrstName);
      HTM_TD_End ();

      /***** Write all rubrics *****/
      for (NumRubric = 0;
	   NumRubric < Rubrics->Num;
	   NumRubric++)
	{
	 DisplayRubric = Rub_Checked (LstRubsSel,Rubrics->Lst[NumRubric]) == HTM_CHECKED ? Lay_DISPLAY :
										        Lay_DONT_DISPLAY;
	 /***** Allocate memory for rubric *****/
	 Rub_RubricConstructor (&Rubric);

	    /***** Get rubric data *****/
	    Rubric.RubCod = Rubrics->Lst[NumRubric];
	    Rub_GetRubricDataByCod (&Rubric);

	    /***** Show table column with the criteria and the total rubric score *****/
	    if (DisplayRubric == Lay_DISPLAY)
	       HTM_TD_Begin ("class=\"RB DAT_SMALL_NOBR_%s LINE_BOTTOM LINE_RIGHT\"",
			     The_GetSuffix ());

	    /* Compute and write the criteria of this rubric */
	    RecursiveTree = RubCri_ComputeAndShowUsrRubricScore (UsrsViewType,
								 UsrDat,
								 &Rubric,
								 DisplayRubric,&TOS,
								 NextAction,Anchor,
								 FuncPars,Args,
								 Settings);
	    /* Total rubric score */
	    if (DisplayRubric == Lay_DISPLAY)
	      {
		  HTM_DIV_Begin ("class=\"LINE_TOP\"");
		     switch (RecursiveTree)
		       {
			case Err_SUCCESS:
			   /* Minimum value */
			   if (Settings->DisplayLimCrit == Lay_DISPLAY)
			     {
			      HTM_SPAN_Begin ("class=\"DAT_SMALL_LIGHT_%s\"",The_GetSuffix ());
				 HTM_OpenParenthesis ();
				 HTM_DoubleFewDigits (Rubric.Values[Rub_MIN]);
				 HTM_Txt ("&le;");
			      HTM_SPAN_End ();
			     }

			   /* Rubric score */
			   HTM_SPAN_Begin ("class=\"DAT_STRONG_%s\"",The_GetSuffix ());
			      HTM_Double2Decimals (Rubric.Score);
			   HTM_SPAN_End ();

			   /* Maximum value */
			   if (Settings->DisplayLimCrit == Lay_DISPLAY)
			     {
			      HTM_SPAN_Begin ("class=\"DAT_SMALL_LIGHT_%s\"",The_GetSuffix ());
				 HTM_Txt ("&le;");
				 HTM_DoubleFewDigits (Rubric.Values[Rub_MAX]);
				 HTM_CloseParenthesis ();
			      HTM_SPAN_End ();
			     }
			   break;
			case Err_ERROR:
			default:
			   Err_RecursiveRubric ();
			   break;
		       }
		   HTM_DIV_End ();
	       HTM_TD_End ();
	      }

	 /***** Free memory used for rubric *****/
	 Rub_RubricDestructor (&Rubric);
	}

   HTM_TR_End ();

   The_ChangeRowColor ();

   /***** Free anchor string *****/
   free (Anchor);
  }

/*****************************************************************************/
/************** Put icon to print rubric based grades of users ***************/
/*****************************************************************************/

static void Rub_PutIconsUsrsRubricBasedGrades (__attribute__((unused)) const void *Args)
  {
   /***** Icon to view rubrics *****/
   Ico_PutContextualIconToView (ActSeeAllRubTch,NULL,NULL,NULL);

   /***** Put icon to print users rubrics *****/
   Ico_PutContextualIconToPrint (ActPrnUsrGra,
				 Rub_PutParsToPrintUsrsRubricBasedGrades,NULL);

   /***** Put icon to show a figure *****/
   Fig_PutIconToShowFigure (Fig_RUBRICS);
  }

static void Rub_PutParsToPrintUsrsRubricBasedGrades (__attribute__((unused)) const void *Args)
  {
   Grp_PutParsCodGrps ();
   Usr_PutParSelectedUsrsCods (&Gbl.Usrs.Selected);
  }

/*****************************************************************************/
/**************** Put icon to print my rubric based grades *******************/
/*****************************************************************************/

static void Rub_PutIconsMyRubricBasedGrades (__attribute__((unused)) const void *Args)
  {
   /***** Icon to view rubrics *****/
   Ico_PutContextualIconToView (ActSeeAllRubStd,NULL,NULL,NULL);

   /***** Put icon to print users rubrics *****/
   Ico_PutContextualIconToPrint (ActPrnMyGra,NULL,NULL);

   /***** Put icon to show a figure *****/
   Fig_PutIconToShowFigure (Fig_RUBRICS);
  }

/*****************************************************************************/
/************************** Show stats about rubrics *************************/
/*****************************************************************************/

void Rub_GetAndShowRubricsStats (Hie_Level_t HieLvl)
  {
   extern const char *Hlp_ANALYTICS_Figures_rubrics;
   extern const char *Txt_FIGURE_TYPES[Fig_NUM_FIGURES];
   extern const char *Txt_Number_of_BR_rubrics;
   extern const char *Txt_Number_of_BR_courses_with_BR_rubrics;
   extern const char *Txt_Average_number_BR_of_rubrics_BR_per_course;
   extern const char *Txt_Average_number_BR_of_criteria_BR_per_rubric;
   unsigned NumRubrics;
   unsigned NumCoursesWithRubrics;
   double NumCriteriaPerRubric;

   /***** Get the number of rubrics from this location *****/
   if ((NumRubrics = Rub_DB_GetNumRubrics (HieLvl)))
     {
      NumCoursesWithRubrics = Rub_DB_GetNumCoursesWithRubrics (HieLvl);
      NumCriteriaPerRubric = Rub_DB_GetNumCriteriaPerRubric (HieLvl);
     }
   else
     {
      NumCoursesWithRubrics = 0;
      NumCriteriaPerRubric = 0.0;
     }

   /***** Begin box and table *****/
   Box_BoxTableBegin (Txt_FIGURE_TYPES[Fig_RUBRICS],NULL,NULL,
                      Hlp_ANALYTICS_Figures_rubrics,Box_NOT_CLOSABLE,2);

      /***** Write table heading *****/
      HTM_TR_Begin (NULL);
	 HTM_TH (Txt_Number_of_BR_rubrics                       ,HTM_HEAD_RIGHT);
	 HTM_TH (Txt_Number_of_BR_courses_with_BR_rubrics       ,HTM_HEAD_RIGHT);
	 HTM_TH (Txt_Average_number_BR_of_rubrics_BR_per_course ,HTM_HEAD_RIGHT);
	 HTM_TH (Txt_Average_number_BR_of_criteria_BR_per_rubric,HTM_HEAD_RIGHT);
      HTM_TR_End ();

      /***** Write number of rubrics *****/
      HTM_TR_Begin (NULL);
	 HTM_TD_Unsigned (NumRubrics);
	 HTM_TD_Unsigned (NumCoursesWithRubrics);
	 HTM_TD_Ratio (NumRubrics,NumCoursesWithRubrics);
	 HTM_TD_Double2Decimals (NumCriteriaPerRubric);
      HTM_TR_End ();

   /***** End table and box *****/
   Box_BoxTableEnd ();
  }
