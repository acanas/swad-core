// swad_project.c: projects (final degree projects, thesis)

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

#define _GNU_SOURCE 		// For asprintf
#include <linux/limits.h>	// For PATH_MAX
#include <stddef.h>		// For NULL
#include <stdio.h>		// For asprintf
#include <stdlib.h>		// For calloc
#include <string.h>		// For string functions

#include "swad_action_list.h"
#include "swad_autolink.h"
#include "swad_box.h"
#include "swad_browser.h"
#include "swad_browser_database.h"
#include "swad_database.h"
#include "swad_department.h"
#include "swad_error.h"
#include "swad_figure.h"
#include "swad_form.h"
#include "swad_global.h"
#include "swad_hidden_visible.h"
#include "swad_hierarchy_type.h"
#include "swad_HTML.h"
#include "swad_ID.h"
#include "swad_notification_type.h"
#include "swad_pagination.h"
#include "swad_parameter.h"
#include "swad_parameter_code.h"
#include "swad_photo.h"
#include "swad_program_resource.h"
#include "swad_project.h"
#include "swad_project_config.h"
#include "swad_project_database.h"
#include "swad_role.h"
#include "swad_rubric.h"
#include "swad_rubric_criteria.h"
#include "swad_rubric_database.h"
#include "swad_setting.h"
#include "swad_string.h"

/*****************************************************************************/
/************** External global variables from others modules ****************/
/*****************************************************************************/

extern struct Globals Gbl;

/*****************************************************************************/
/************************* Private constants and types ***********************/
/*****************************************************************************/

/***** Parameters used to filter listing of projects *****/
#define Prj_PAR_FILTER_ROL_PRJ_NAME	"FilRolPrj"
#define Prj_PAR_FILTER_ASG_NON_NAME	"FilAsgNon"
#define Prj_PAR_FILTER_HID_VIS_NAME	"FilHidVis"
#define Prj_PAR_FILTER_FAULTIN_NAME	"FilFaulti"
#define Prj_PAR_FILTER_REVIEW_NAME	"FilReview"
#define Prj_PAR_FILTER_DPT_COD_NAME	"FilDptCod"

/***** User roles are shown in this order *****/
#define Prj_NUM_ROLES_TO_SHOW 3
static Prj_RoleInProject_t Prj_RolesToShow[Prj_NUM_ROLES_TO_SHOW] =
  {
   Prj_ROLE_STD,	// Student
   Prj_ROLE_TUT,	// Tutor
   Prj_ROLE_EVL,	// Evaluator
  };
static const char *RoleIcon[Prj_NUM_ROLES_IN_PROJECT] =
  {
   [Prj_ROLE_UNK] = NULL,
   [Prj_ROLE_STD] = "person.svg",
   [Prj_ROLE_TUT] = "people-pulling.svg",
   [Prj_ROLE_EVL] = "people-line.svg",	// "people-group.svg"
  };

/***** Assigned/non-assigned project *****/
static const char *AssignedNonassigIcon[Prj_NUM_ASSIGNED] =
  {
   [Prj_NONASSIG] = "person-circle-question.svg",
   [Prj_ASSIGNED] = "person-circle-check.svg",
  };

/***** Review status *****/
static struct
  {
   const char *Icon;
   Ico_Color_t Color;
  } ReviewIcon[Prj_NUM_REVIEW_STATUS] =
  {
   [Prj_UNREVIEWED] = {"file-circle-question.svg"   ,Ico_BLACK},
   [Prj_UNAPPROVED] = {"file-circle-exclamation.svg",Ico_RED  },
   [Prj_APPROVED  ] = {"file-circle-check.svg"      ,Ico_GREEN},
/*
   [Prj_UNREVIEWED] = {"filter-circle-xmark.svg",Ico_BLACK},
   [Prj_UNAPPROVED] = {"thumbs-down.svg"        ,Ico_RED  },
   [Prj_APPROVED  ] = {"thumbs-up.svg"          ,Ico_GREEN},
*/
  };

/***** Locked/unlocked project edition *****/
static struct
  {
   const char *Icon;
   Ico_Color_t Color;
   Act_Action_t Action;
  } Prj_LockUnlock[Prj_NUM_LOCKED] =
  {
   [Prj_LOCKED  ] = {"lock.svg"  ,Ico_RED  ,ActUnlPrj},
   [Prj_UNLOCKED] = {"unlock.svg",Ico_GREEN,ActLckPrj},
  };

/***** List of users to select one or more members
       to be added to a project *****/
struct Usr_SelectedUsrs Prj_MembersToAdd =
  {
   .List =
     {
      NULL,	// Rol_UNK
      NULL,	// Rol_GST
      NULL,	// Rol_USR
      NULL,	// Rol_STD
      NULL,	// Rol_NET
      NULL,	// Rol_TCH
      NULL,	// Rol_DEG_ADM
      NULL,	// Rol_CTR_ADM
      NULL,	// Rol_INS_ADM
      NULL,	// Rol_SYS_ADM
     },
   .Status    = Cac_INVALID,
   .ParSuffix = "Member",
   .Action    = Usr_ACT_UNKNOWN,
  };

/***** Type of view when writing one project *****/
typedef enum
  {
   Prj_DONT_PUT_WARNING,
   Prj_PUT_WARNING,
  } Prj_Warning_t;

extern const char *Txt_Yes;
extern const char *Txt_No;
static struct
  {
   const char **Txt;
   const char *YN;
  } Prj_Assigned[Prj_NUM_ASSIGNED] =
  {
   [Prj_NONASSIG] = {&Txt_No ,"N"},
   [Prj_ASSIGNED] = {&Txt_Yes,"Y"},
  };

/*****************************************************************************/
/******************************* Private types *******************************/
/*****************************************************************************/

struct Prj_Faults
  {
   Err_SuccessOrError_t Prj;
   Err_SuccessOrError_t Title;
   Err_SuccessOrError_t Description;
   Err_SuccessOrError_t NumStds;
   Err_SuccessOrError_t Assigned;
   Err_SuccessOrError_t ReviewStatus;
   Err_SuccessOrError_t ModifTime;
  };

/*****************************************************************************/
/***************************** Private variables *****************************/
/*****************************************************************************/

static long Prj_PrjCod = -1L;

/*****************************************************************************/
/***************************** Private prototypes ****************************/
/*****************************************************************************/

static void Prj_ReqUsrsToSelect (void *Prjs);
static void Prj_GetSelectedUsrsAndShowTheirPrjs (struct Prj_Projects *Prjs);
static void Prj_ShowPrjsInThisPage (void *Prjs);

static void Prj_ShowFormToFilterByUsrs (const struct Prj_Projects *Prjs);
static void Prj_ShowFormToFilterByRoleInPrj (const struct Prj_Projects *Prjs);
static void Prj_ShowFormToFilterByAssignation (const struct Prj_Projects *Prjs);
static void Prj_ShowFormToFilterByVisibility (const struct Prj_Projects *Prjs);
static void Prj_ShowFormToFilterByFaultiness (const struct Prj_Projects *Prjs);
static void Prj_ShowFormToFilterByReview (const struct Prj_Projects *Prjs);
static void Prj_ShowFormToFilterByDepartment (const struct Prj_Projects *Prjs);

static Usr_Can_t Prj_CheckIfICanViewPrjFiles (long PrjCod);

static void Prj_PutParRolPrj (unsigned RolPrj);
static void Prj_PutParAssign (unsigned Assign);
static void Prj_PutParHidden (unsigned Hidden);
static void Prj_PutParFaulti (unsigned Faulti);
static void Prj_PutParReview (unsigned Review);
static void Prj_PutParFilterDptCod (long DptCod);

static Usr_Who_t Prj_GetParWho (void);
static unsigned Prj_GetParRolPrj (void);
static unsigned Prj_GetParAssign (void);
static unsigned Prj_GetParHidden (void);
static unsigned Prj_GetParFaulti (void);
static unsigned Prj_GetParReview (void);
static long Prj_GetParFilterDptCod (void);

static void Prj_ShowProjectsHead (struct Prj_Projects *Prjs);
static void Prj_ShowTableAllProjectsHead (void);
static Usr_Can_t Prj_CheckIfICanCreatePrjs (const struct Prj_Projects *Prjs);
static void Prj_PutIconToCreateNewPrj (struct Prj_Projects *Prjs);
static void Prj_PutIconToShowAllData (struct Prj_Projects *Prjs);

static void Prj_PutIconsOnePrj (const void *Prjs);

//---------------------- Show one project in a row ----------------------------
static void Prj_ShowPrjRow (struct Prj_Projects *Prjs);
static void Prj_ShowFirstRow (struct Prj_Projects *Prjs,
                                     const char *ClassData,
                                     const struct Prj_Faults *Faults,
                                     unsigned UniqueId,
                                     const char *Anchor);
static void Prj_ShowPrjDpt (const struct Prj_Projects *Prjs,
                            const char *ClassData);
static void Prj_ShowReviewStatus (struct Prj_Projects *Prjs,
                                  const char *ClassLabel,
                                  const char *ClassData,
                                  const struct Prj_Faults *Faults,
                                  const char *Anchor);
static void Prj_PutSelectorReviewStatus (struct Prj_Projects *Prjs);
static Usr_Can_t Prj_CheckIfICanReviewProjects (void);
static void Prj_ShowAssigned (const struct Prj_Projects *Prjs,
                              const char *ClassLabel,
                              const char *ClassData,
                              const struct Prj_Faults *Faults);
static void Prj_ShowNumStds (const struct Prj_Projects *Prjs,
                             const char *ClassLabel,
                             const char *ClassData,
                             const struct Prj_Faults *Faults);
static void Prj_ShowMembers (struct Prj_Projects *Prjs);
static void Prj_ShowProjectMembersWithARole (struct Prj_Projects *Prjs,
                                             Prj_RoleInProject_t RoleInPrj);
static void Prj_PutLinkToShowHiddenInfo (const struct Prj_Projects *Prjs,
                                         unsigned UniqueId);
static void Prj_ShowProposal (const struct Prj_Projects *Prjs,
                              const char *ClassLabel,
                              const char *ClassData,
                              unsigned UniqueId);
static void Prj_ShowTxtField (const struct Prj_Projects *Prjs,
                              const char *ClassLabel,
                              const char *ClassData,
                              const char *id,unsigned UniqueId,
                              const char *Label,char *TxtField,
			      Prj_Warning_t Warning);
static void Prj_ShowURL (const struct Prj_Projects *Prjs,
                         const char *ClassLabel,
                         const char *ClassData,
                         const char *id,unsigned UniqueId);

//------------------------------------------------ ----------------------------
static void Prj_CheckIfPrjIsFaulty (long PrjCod,struct Prj_Faults *Faults);
static void Prj_PutWarningIcon (void);
static void Prj_PutIconToTogglePrj (unsigned UniqueId,
                                    const char *Icon,const char *Text);
static void Prj_ShowTableAllPrjsOneRow (struct Prj_Project *Prj);
static void Prj_ShowTableAllPrjsDpt (const struct Prj_Project *Prj);
static void Prj_ShowTableAllPrjsTxtField (struct Prj_Project *Prj,
                                          char *TxtField);
static void Prj_ShowTableAllPrjsURL (const struct Prj_Project *Prj);
static void Prj_ShowTableAllPrjsMembersWithARole (const struct Prj_Project *Prj,
                                                  Prj_RoleInProject_t RoleInPrj);

static Prj_RoleInProject_t Prj_ConvertUnsignedStrToRoleInPrj (const char *UnsignedStr);

static void Prj_FormToSelectStds (void *Prjs);
static void Prj_FormToSelectTuts (void *Prjs);
static void Prj_FormToSelectEvls (void *Prjs);
static void Prj_FormToSelectUsrs (struct Prj_Projects *Prjs,
                                  Prj_RoleInProject_t RoleInPrj);
static void Prj_AddStds (void *Prjs);
static void Prj_AddTuts (void *Prjs);
static void Prj_AddEvls (void *Prjs);
static void Prj_AddUsrsToPrj (struct Prj_Projects *Prjs,
			      Prj_RoleInProject_t RoleInPrj);
static void Prj_ReqRemUsrFromPrj (struct Prj_Projects *Prjs,
                                  Prj_RoleInProject_t RoleInPrj);
static void Prj_RemUsrFromPrj (Prj_RoleInProject_t RoleInPrj);

static Prj_Order_t Prj_GetParPrjOrder (void);

static void Prj_PutIconsToRemEditOnePrj (const struct Prj_Projects *Prjs,
                                         const char *Anchor);

static Usr_Can_t Prj_CheckIfICanEditPrj (const struct Prj_Project *Prj);

static void Prj_GetListPrjs (struct Prj_Projects *Prjs);

static Prj_Locked_t Prj_GetLockedFromYN (char Ch);
static Prj_Assigned_t Prj_GetAssignedFromYN (char Ch);

static void Prj_ResetPrj (struct Prj_Project *Prj);

static void Prj_HideUnhidePrj (HidVis_HiddenOrVisible_t HiddenOrVisible);

static void Prj_ReqCreatOrEditPrj (struct Prj_Projects *Prjs,
				   Lay_Highlight_t Highlight);
static void Prj_PutFormPrj (struct Prj_Projects *Prjs,
			    Lay_Highlight_t Highlight,OldNew_OldNew_t OldNewPrj);
static void Prj_EditOnePrjTxtArea (const char *Id,
                                   const char *Label,char *TxtField,
                                   unsigned NumRows,
                                   HTM_Attributes_t Attributes);

static void Prj_CreatePrj (struct Prj_Project *Prj);
static void Prj_UpdatePrj (struct Prj_Project *Prj);

static void Prj_PutIconsToLockUnlockAllPrjs (struct Prj_Projects *Prjs);

static void Prj_FormLockUnlock (const struct Prj_Project *Prj);
static void Prj_PutIconOffLockedUnlocked (const struct Prj_Project *Prj);

//---------------------------- Review status ----------------------------------
static Prj_ReviewStatus_t Prj_GetParReviewStatus (void);

//------------------------------- Rubrics -------------------------------------
static void Prj_ShowRubrics (struct Prj_Projects *Prjs);
static void Prj_GetListStdUsrCodsInPrj (struct Prj_Projects *Prjs,
				        struct Usr_ListUsrCods *ListCods);
static void Prj_ListOrPrintStdsRubricsCrs (struct Prj_Projects *Prjs);
static void Prj_ShowRubricsOfType (struct Prj_Projects *Prjs,
                                   PrjCfg_RubricType_t RubricType);
static Usr_Can_t Prj_CheckIfICanViewRubric (long PrjCod,PrjCfg_RubricType_t WhichRubric);
static Usr_Can_t Prj_CheckIfICanFillRubric (long PrjCod,PrjCfg_RubricType_t WhichRubric);

/*****************************************************************************/
/******* Set/get project code (used to pass parameter to file browser) *******/
/*****************************************************************************/

void Prj_SetPrjCod (long PrjCod)
  {
   Prj_PrjCod = PrjCod;
  }

long Prj_GetPrjCod (void)
  {
   return Prj_PrjCod;
  }

/*****************************************************************************/
/*********** Reset projects and read configuration from database *************/
/*****************************************************************************/

void Prj_ResetPrjsAndReadConfig (struct Prj_Projects *Prjs)
  {
   /***** Filters *****/
   Prjs->Filter.Who	= Prj_FILTER_WHO_DEFAULT;
   Prjs->Filter.RolPrj	= Prj_FILTER_ROLE_UNK_DEFAULT |
			  Prj_FILTER_ROLE_STD_DEFAULT |
			  Prj_FILTER_ROLE_TUT_DEFAULT |
			  Prj_FILTER_ROLE_EVL_DEFAULT;
   Prjs->Filter.Assign	= Prj_FILTER_ASSIGNED_DEFAULT |
			  Prj_FILTER_NONASSIG_DEFAULT;
   Prjs->Filter.Hidden	= Prj_FILTER_HIDDEN_DEFAULT |
			  Prj_FILTER_VISIBL_DEFAULT;
   Prjs->Filter.Faulti	= Prj_FILTER_FAULTY_DEFAULT |
			  Prj_FILTER_FAULTLESS_DEFAULT;
   Prjs->Filter.Review	= Prj_FILTER_UNREVIEWED_DEFAULT |
			  Prj_FILTER_UNAPPROVED_DEFAULT |
			  Prj_FILTER_APPROVED_DEFAULT;
   Prjs->Filter.DptCod	= Prj_FILTER_DPT_DEFAULT;

   /***** Project list *****/
   Prjs->LstReadStatus	= Cac_INVALID;	// List is not read
   Prjs->Num		= 0;
   Prjs->LstPrjCods 	= NULL;
   Prjs->SelectedOrder	= Prj_ORDER_DEFAULT;
   Prjs->ThisPage	= 0;
   Prjs->NumIndex	= 0;	// 0 ==> selected project shown before list of projects
   Prjs->Prj.PrjCod	=
   Prjs->SelectedPrjCod	= -1L;
   Prjs->EnUsrCod	= NULL;

   /***** Read project configuration from database *****/
   PrjCfg_GetConfig (&Prjs->Config);
  }

/*****************************************************************************/
/**************************** List users to select ***************************/
/*****************************************************************************/

void Prj_ListUsrsToSelect (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_DONT_USE_LIST_SELECTED_USERS);

   /***** Show list of users to select some of them *****/
   Prj_ReqUsrsToSelect (&Prjs);
  }

static void Prj_ReqUsrsToSelect (void *Prjs)
  {
   extern const char *Hlp_ASSESSMENT_Projects;
   extern const char *Txt_Projects;

   /***** List users to select some of them *****/
   Usr_PutFormToSelectUsrsToGoToAct (&Gbl.Usrs.Selected,
				     ActSeeAllPrj,Prj_PutCurrentPars,Prjs,
				     Txt_Projects,NULL,NULL,
				     Hlp_ASSESSMENT_Projects,
				     Btn_CONTINUE,
				     Frm_DONT_PUT_FORM);	// Do not put form with date range
  }

/*****************************************************************************/
/******* Get parameters and show all projects (depending on filters) *********/
/*****************************************************************************/

void Prj_SeeAllProjects (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);

   /***** Show projects *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/******************************* Show projects *******************************/
/*****************************************************************************/

void Prj_ShowProjects (struct Prj_Projects *Prjs)
  {
   switch (Prjs->Filter.Who)
     {
      case Usr_WHO_NONE:
      case Usr_WHO_ME:
      case Usr_WHO_ALL:
	 /* Show my projects / all projects */
         Prj_ShowPrjsInThisPage (Prjs);
	 break;
      case Usr_WHO_SELECTED:
	 /* Get selected users and show their projects */
         Prj_GetSelectedUsrsAndShowTheirPrjs (Prjs);
         break;
      default:
	 Err_WrongWhoExit ();
	 break;
     }
  }

/*****************************************************************************/
/****** Get and check list of selected users, and show users' projects *******/
/*****************************************************************************/

static void Prj_GetSelectedUsrsAndShowTheirPrjs (struct Prj_Projects *Prjs)
  {
   Usr_GetSelectedUsrsAndGoToAct (&Gbl.Usrs.Selected,
				  Prj_ShowPrjsInThisPage,Prjs,	// when user(s) selected
                                  Prj_ReqUsrsToSelect,Prjs);	// when no user selected
  }

/*****************************************************************************/
/********************** Show selected projects in a table ********************/
/*****************************************************************************/

void Prj_ShowTableSelectedPrjs (void)
  {
   extern const char *Txt_No_projects;
   struct Prj_Projects Prjs;
   unsigned NumPrj;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);

   /***** Get list of projects *****/
   Prj_GetListPrjs (&Prjs);

   if (Prjs.Num)
     {
      /***** Allocate memory for the project *****/
      Prj_AllocMemPrj (&Prjs.Prj);

      /***** Begin table *****/
      HTM_TABLE_BeginWidePadding (2);

         /***** Table head *****/
	 Prj_ShowTableAllProjectsHead ();

	 /***** Write all projects *****/
	 for (NumPrj = 0, The_ResetRowColor ();
	      NumPrj < Prjs.Num;
	      NumPrj++, The_ChangeRowColor ())
	   {
	    Prjs.Prj.PrjCod = Prjs.LstPrjCods[NumPrj];
	    Prj_ShowTableAllPrjsOneRow (&Prjs.Prj);
	   }

      /***** End table *****/
      HTM_TABLE_End ();

      /***** Free memory of the project *****/
      Prj_FreeMemPrj (&Prjs.Prj);
     }
   else	// No projects created
      Ale_ShowAlert (Ale_INFO,Txt_No_projects);

   /***** Free list of projects *****/
   Prj_FreeListPrjs (&Prjs);
  }

/*****************************************************************************/
/****************** Show the projects in current page ************************/
/*****************************************************************************/

static void Prj_ShowPrjsInThisPage (void *Prjs)
  {
   extern const char *Hlp_ASSESSMENT_Projects;
   extern const char *Txt_Projects;
   extern const char *Txt_Filters;
   extern const char *Txt_Users;
   extern const char *Txt_Roles;
   extern const char *Txt_Assignation;
   extern const char *Txt_Visibility;
   extern const char *Txt_Faultiness;
   extern const char *Txt_Review;
   extern const char *Txt_Department;
   extern const char *Txt_No_projects;
#define Prj_NUM_FILTERS 7
   static struct
     {
      const char **Label;
      void (*FuncToShowForm) (const struct Prj_Projects *Prjs);
     } Filters[Prj_NUM_FILTERS] =
     {
        {&Txt_Users		,Prj_ShowFormToFilterByUsrs	  },
        {&Txt_Roles		,Prj_ShowFormToFilterByRoleInPrj  },
        {&Txt_Assignation	,Prj_ShowFormToFilterByAssignation},
        {&Txt_Visibility	,Prj_ShowFormToFilterByVisibility },
        {&Txt_Faultiness	,Prj_ShowFormToFilterByFaultiness },
        {&Txt_Review		,Prj_ShowFormToFilterByReview     },
        {&Txt_Department	,Prj_ShowFormToFilterByDepartment },
     };
   size_t Filter;
   struct Pag_Pagination Pagination;
   unsigned NumPrj;

   if (Prjs)
     {
      /***** Students will see only visible projects *****/
      if (Gbl.Usrs.Me.Role.Logged == Rol_STD)
	 ((struct Prj_Projects *) Prjs)->Filter.Hidden &= ~(1 << HidVis_HIDDEN);

      /***** Get list of projects *****/
      Prj_GetListPrjs ((struct Prj_Projects *) Prjs);

      /***** Compute variables related to pagination *****/
      Pagination.NumItems = ((struct Prj_Projects *) Prjs)->Num;
      Pagination.ThisPage = ((struct Prj_Projects *) Prjs)->ThisPage;
      Pag_CalculatePagination (&Pagination);
      ((struct Prj_Projects *) Prjs)->ThisPage = Pagination.ThisPage;

      /***** Begin box *****/
      Box_BoxBegin (Txt_Projects,Prj_PutIconsListPrjs,Prjs,
		    Hlp_ASSESSMENT_Projects,Box_NOT_CLOSABLE);

	 /***** Filters to choice which projects to show *****/
	 HTM_FIELDSET_Begin (NULL);
	    HTM_LEGEND (Txt_Filters);
	    HTM_TABLE_BeginCenterPadding (2);
	       for (Filter = 0;
		    Filter < Prj_NUM_FILTERS;
		    Filter++)
		 {
		  HTM_TR_Begin (NULL);
		     Frm_LabelColumn ("Frm_C1 RT","",*Filters[Filter].Label);
		     HTM_TD_Begin ("class=\"Frm_C2 LT\"");
			HTM_LABEL_Begin ("class=\"FORM_IN_%s\"",The_GetSuffix ());
			   Filters[Filter].FuncToShowForm ((struct Prj_Projects *) Prjs);
			HTM_LABEL_End ();
		     HTM_TD_End ();
		  HTM_TR_End ();
		 }
	   HTM_TABLE_End ();
	 HTM_FIELDSET_End ();

	 /***** Project listing *****/
	 if (((struct Prj_Projects *) Prjs)->Num)
	   {
	    /* Write links to pages */
	    Pag_WriteLinksToPagesCentered (Pag_PROJECTS,&Pagination,
					   (struct Prj_Projects *) Prjs,-1L);

	    /* Allocate memory for the project */
	    Prj_AllocMemPrj (&((struct Prj_Projects *) Prjs)->Prj);

	    /* Begin table */
	    HTM_TABLE_Begin ("TBL_SCROLL");

	       /* Table head */
	       ((struct Prj_Projects *) Prjs)->View = Prj_LIST_PROJECTS;
	       Prj_ShowProjectsHead ((struct Prj_Projects *) Prjs);

	       /* Write all projects */
	       for (NumPrj  = Pagination.FirstItemVisible, The_ResetRowColor ();
		    NumPrj <= Pagination.LastItemVisible;
		    NumPrj++, The_ChangeRowColor ())
		 {
		  /* Get project data */
		  ((struct Prj_Projects *) Prjs)->Prj.PrjCod = ((struct Prj_Projects *) Prjs)->LstPrjCods[NumPrj - 1];
		  Prj_GetPrjDataByCod (&((struct Prj_Projects *) Prjs)->Prj);

		  /* Number of index */
		  switch (((struct Prj_Projects *) Prjs)->SelectedOrder)
		    {
		     case Prj_ORDER_START_TIME:
		     case Prj_ORDER_END_TIME:
			// NumPrj: 1, 2, 3 ==> NumIndex = 3, 2, 1
			((struct Prj_Projects *) Prjs)->NumIndex = ((struct Prj_Projects *) Prjs)->Num + 1 - NumPrj;
			break;
		     default:
			// NumPrj: 1, 2, 3 ==> NumIndex = 1, 2, 3
			((struct Prj_Projects *) Prjs)->NumIndex = NumPrj;
			break;
		    }

		  /* Show project */
		  ((struct Prj_Projects *) Prjs)->View = Prj_LIST_PROJECTS;
		  Prj_ShowPrjRow ((struct Prj_Projects *) Prjs);
		 }

	    /* End table */
	    HTM_TABLE_End ();

	    /* Free memory of the project */
	    Prj_FreeMemPrj (&((struct Prj_Projects *) Prjs)->Prj);

	    /* Write again links to pages */
	    Pag_WriteLinksToPagesCentered (Pag_PROJECTS,&Pagination,
					   (struct Prj_Projects *) Prjs,-1L);
	   }
	 else	// No projects created
	    Ale_ShowAlert (Ale_INFO,Txt_No_projects);

      /***** End box *****/
      Box_BoxEnd ();

      /***** Free list of projects *****/
      Prj_FreeListPrjs ((struct Prj_Projects *) Prjs);
     }
  }

/*****************************************************************************/
/**** Show form to choice only my projects, some projects or all projects ****/
/*****************************************************************************/

static void Prj_ShowFormToFilterByUsrs (const struct Prj_Projects *Prjs)
  {
   struct Prj_Filter Filter;
   Usr_Who_t Who;
   unsigned Mask = 1 << Usr_WHO_NONE |
		   1 << Usr_WHO_ME |
	           1 << Usr_WHO_SELECTED |
		   1 << Usr_WHO_ALL;

   for (Who  = (Usr_Who_t) 1;
	Who <= (Usr_Who_t) (Usr_NUM_WHO - 1);
	Who++)
      if (Mask & (1 << Who))
	{
	 Set_BeginPref (Who == Prjs->Filter.Who);
	    Frm_BeginForm (Who == Usr_WHO_SELECTED ? ActReqUsrPrj :
						     ActSeeAllPrj);

	       Filter.Who    = Who;
	       Filter.RolPrj = Prjs->Filter.RolPrj;
	       Filter.Assign = Prjs->Filter.Assign;
	       Filter.Hidden = Prjs->Filter.Hidden;
	       Filter.Faulti = Prjs->Filter.Faulti;
	       Filter.Review = Prjs->Filter.Review;
	       Filter.DptCod = Prjs->Filter.DptCod;
	       Prj_PutPars (&Filter,
			    Prjs->SelectedOrder,
			    Prjs->ThisPage,
			    -1L,
			    NULL,	// Selected encrypted user code
			    Usr_DONT_USE_LIST_SELECTED_USERS);
	       Usr_PutWhoIcon (Who);
	    Frm_EndForm ();
	 Set_EndPref ();
	}
  }

/*****************************************************************************/
/********** Show form to select projects depending on roles **********/
/*****************************************************************************/

static void Prj_ShowFormToFilterByRoleInPrj (const struct Prj_Projects *Prjs)
  {
   extern const char *Txt_PROJECT_ROLES_SINGUL_Abc[Prj_NUM_ROLES_IN_PROJECT];
   struct Prj_Filter Filter;
   Prj_RoleInProject_t RoleInPrj;

   for (RoleInPrj  = (Prj_RoleInProject_t) 1;
	RoleInPrj <= (Prj_RoleInProject_t) (Prj_NUM_ROLES_IN_PROJECT - 1);
	RoleInPrj++)
     {
      Set_BeginPref ((Prjs->Filter.RolPrj & (1 << RoleInPrj)));
	 Frm_BeginForm (ActSeeAllPrj);
	    Filter.Who    = Prjs->Filter.Who;
	    Filter.RolPrj = Prjs->Filter.RolPrj ^ (1 << RoleInPrj);	// Toggle
	    Filter.Assign = Prjs->Filter.Assign;
	    Filter.Hidden = Prjs->Filter.Hidden;
	    Filter.Faulti = Prjs->Filter.Faulti;
	    Filter.Review = Prjs->Filter.Review;
	    Filter.DptCod = Prjs->Filter.DptCod;
	    Prj_PutPars (&Filter,
			 Prjs->SelectedOrder,
			 Prjs->ThisPage,
			 -1L,
			 NULL,	// Selected encrypted user code
			 Usr_USE_LIST_SELECTED_USERS);
	    Ico_PutSettingIconLink (RoleIcon[RoleInPrj],Ico_BLACK,
				    Txt_PROJECT_ROLES_SINGUL_Abc[RoleInPrj]);
	 Frm_EndForm ();
      Set_EndPref ();
     }
  }

/*****************************************************************************/
/*********** Show form to select assigned / non-assigned projects ************/
/*****************************************************************************/

static void Prj_ShowFormToFilterByAssignation (const struct Prj_Projects *Prjs)
  {
   extern const char *Txt_PROJECT_NONASSIGNED_ASSIGNED_PLURAL[Prj_NUM_ASSIGNED];
   struct Prj_Filter Filter;
   Prj_Assigned_t Assign;

   for (Assign  = (Prj_Assigned_t) 0;
	Assign <= (Prj_Assigned_t) (Prj_NUM_ASSIGNED - 1);
	Assign++)
     {
      Set_BeginPref ((Prjs->Filter.Assign & (1 << Assign)));
	 Frm_BeginForm (ActSeeAllPrj);
	    Filter.Who    = Prjs->Filter.Who;
	    Filter.RolPrj = Prjs->Filter.RolPrj;
	    Filter.Assign = Prjs->Filter.Assign ^ (1 << Assign);	// Toggle
	    Filter.Hidden = Prjs->Filter.Hidden;
	    Filter.Faulti = Prjs->Filter.Faulti;
	    Filter.Review = Prjs->Filter.Review;
	    Filter.DptCod = Prjs->Filter.DptCod;
	    Prj_PutPars (&Filter,
			 Prjs->SelectedOrder,
			 Prjs->ThisPage,
			 -1L,
			 NULL,	// Selected encrypted user code
			 Usr_USE_LIST_SELECTED_USERS);
	    Ico_PutSettingIconLink (AssignedNonassigIcon[Assign],Ico_BLACK,
				    Txt_PROJECT_NONASSIGNED_ASSIGNED_PLURAL[Assign]);
	 Frm_EndForm ();
      Set_EndPref ();
     }
  }

/*****************************************************************************/
/************* Show form to select hidden / visible projects *****************/
/*****************************************************************************/

static void Prj_ShowFormToFilterByVisibility (const struct Prj_Projects *Prjs)
  {
   extern struct Ico_IconColor Ico_HiddenVisible[HidVis_NUM_HIDDEN_VISIBLE];
   extern const char *Txt_PROJECT_HIDDEN_VISIBL_PROJECTS[HidVis_NUM_HIDDEN_VISIBLE];
   struct Prj_Filter Filter;
   HidVis_HiddenOrVisible_t HidVis;

   for (HidVis  = (HidVis_HiddenOrVisible_t) 0;
	HidVis <= (HidVis_HiddenOrVisible_t) (HidVis_NUM_HIDDEN_VISIBLE - 1);
	HidVis++)
     {
      Set_BeginPref ((Prjs->Filter.Hidden & (1 << HidVis)));
	 Frm_BeginForm (ActSeeAllPrj);
	    Filter.Who    = Prjs->Filter.Who;
	    Filter.RolPrj = Prjs->Filter.RolPrj;
	    Filter.Assign = Prjs->Filter.Assign;
	    Filter.Hidden = Prjs->Filter.Hidden ^ (1 << HidVis);	// Toggle
	    Filter.Faulti = Prjs->Filter.Faulti;
	    Filter.Review = Prjs->Filter.Review;
	    Filter.DptCod = Prjs->Filter.DptCod;
	    Prj_PutPars (&Filter,
			 Prjs->SelectedOrder,
			 Prjs->ThisPage,
			 -1L,
			 NULL,	// Selected encrypted user code
			 Usr_USE_LIST_SELECTED_USERS);
	    Ico_PutSettingIconLink (Ico_HiddenVisible[HidVis].Icon,
				    Ico_HiddenVisible[HidVis].Color,
				    Txt_PROJECT_HIDDEN_VISIBL_PROJECTS[HidVis]);
	 Frm_EndForm ();
      Set_EndPref ();
     }
  }

/*****************************************************************************/
/************** Show form to select faulty/faultless projects ****************/
/*****************************************************************************/

static void Prj_ShowFormToFilterByFaultiness (const struct Prj_Projects *Prjs)
  {
   extern const char *Txt_PROJECT_FAULTY_FAULTLESS_PROJECTS[Prj_NUM_FAULTINESS];
   struct Prj_Filter Filter;
   Prj_Faultiness_t Faultiness;
   struct
     {
      const char *Icon;
      Ico_Color_t Color;
     } FaultinessIcon[Prj_NUM_FAULTINESS] =
     {
      [Prj_FAULTY   ] = {"exclamation-triangle.svg",Ico_YELLOW},
      [Prj_FAULTLESS] = {"check-circle.svg"        ,Ico_GREEN },
     };

   for (Faultiness  = (Prj_Faultiness_t) 0;
	Faultiness <= (Prj_Faultiness_t) (Prj_NUM_FAULTINESS - 1);
	Faultiness++)
     {
      Set_BeginPref ((Prjs->Filter.Faulti & (1 << Faultiness)));
	 Frm_BeginForm (ActSeeAllPrj);
	    Filter.Who    = Prjs->Filter.Who;
	    Filter.RolPrj = Prjs->Filter.RolPrj;
	    Filter.Assign = Prjs->Filter.Assign;
	    Filter.Hidden = Prjs->Filter.Hidden;
	    Filter.Faulti = Prjs->Filter.Faulti ^ (1 << Faultiness);	// Toggle
	    Filter.Review = Prjs->Filter.Review;
	    Filter.DptCod = Prjs->Filter.DptCod;
	    Prj_PutPars (&Filter,
			 Prjs->SelectedOrder,
			 Prjs->ThisPage,
			 -1L,
			 NULL,	// Selected encrypted user code
			 Usr_USE_LIST_SELECTED_USERS);
	    Ico_PutSettingIconLink (FaultinessIcon[Faultiness].Icon,
				    FaultinessIcon[Faultiness].Color,
				    Txt_PROJECT_FAULTY_FAULTLESS_PROJECTS[Faultiness]);
	 Frm_EndForm ();
      Set_EndPref ();
     }
  }

/*****************************************************************************/
/********** Show form to select projects depending on review status **********/
/*****************************************************************************/

static void Prj_ShowFormToFilterByReview (const struct Prj_Projects *Prjs)
  {
   extern const char *Txt_PROJECT_REVIEW_PLURAL[Prj_NUM_REVIEW_STATUS];
   struct Prj_Filter Filter;
   Prj_ReviewStatus_t ReviewStatus;

   for (ReviewStatus  = (Prj_ReviewStatus_t) 0;
	ReviewStatus <= (Prj_ReviewStatus_t) (Prj_NUM_REVIEW_STATUS - 1);
	ReviewStatus++)
     {
      Set_BeginPref ((Prjs->Filter.Review & (1 << ReviewStatus)));
	 Frm_BeginForm (ActSeeAllPrj);
	    Filter.Who    = Prjs->Filter.Who;
	    Filter.RolPrj = Prjs->Filter.RolPrj;
	    Filter.Assign = Prjs->Filter.Assign;
	    Filter.Hidden = Prjs->Filter.Hidden;
	    Filter.Faulti = Prjs->Filter.Faulti;
	    Filter.Review = Prjs->Filter.Review ^ (1 << ReviewStatus);	// Toggle
	    Filter.DptCod = Prjs->Filter.DptCod;
	    Prj_PutPars (&Filter,
			 Prjs->SelectedOrder,
			 Prjs->ThisPage,
			 -1L,
			 NULL,	// Selected encrypted user code
			 Usr_USE_LIST_SELECTED_USERS);
	    Ico_PutSettingIconLink (ReviewIcon[ReviewStatus].Icon,
				    ReviewIcon[ReviewStatus].Color,
				    Txt_PROJECT_REVIEW_PLURAL[ReviewStatus]);
	 Frm_EndForm ();
      Set_EndPref ();
     }
  }

/*****************************************************************************/
/*************** Show form to filter projects by department ******************/
/*****************************************************************************/

static void Prj_ShowFormToFilterByDepartment (const struct Prj_Projects *Prjs)
  {
   extern const char *Txt_Any_department;
   struct Prj_Filter Filter;
   char *SelectClass;

   /***** Begin form *****/
   Frm_BeginForm (ActSeeAllPrj);
      Filter.Who    = Prjs->Filter.Who;
      Filter.RolPrj = Prjs->Filter.RolPrj;
      Filter.Assign = Prjs->Filter.Assign;
      Filter.Hidden = Prjs->Filter.Hidden;
      Filter.Faulti = Prjs->Filter.Faulti;
      Filter.Review = Prjs->Filter.Review;
      Filter.DptCod = Prj_FILTER_DPT_DEFAULT;	// Do not put department parameter here
      Prj_PutPars (&Filter,
		   Prjs->SelectedOrder,
		   Prjs->ThisPage,
		   -1L,
		   NULL,	// Selected encrypted user code
		   Usr_USE_LIST_SELECTED_USERS);

      /***** Write selector with departments *****/
      if (asprintf (&SelectClass,"Frm_C2_INPUT INPUT_%s",The_GetSuffix ()) < 0)
	 Err_NotEnoughMemoryExit ();
      Dpt_WriteSelectorDpt (Gbl.Hie.Node[Hie_INS].HieCod,	// Departments in current institution
				   Prjs->Filter.DptCod,			// Selected department
				   Prj_PAR_FILTER_DPT_COD_NAME,		// Parameter name
				   SelectClass,				// Selector class
				   -1L,					// First option
				   Txt_Any_department,			// Text when no department selected
				   HTM_SUBMIT_ON_CHANGE);
      free (SelectClass);

   /***** End form *****/
   Frm_EndForm ();
  }

/*****************************************************************************/
/******************** Can I view files of a given project? *******************/
/*****************************************************************************/

static Usr_Can_t Prj_CheckIfICanViewPrjFiles (long PrjCod)
  {
   switch (Gbl.Usrs.Me.Role.Logged)
     {
      case Rol_STD:
      case Rol_NET:
	 return Prj_GetMyRolesInPrj (PrjCod) ? Usr_CAN :	// Am I a member?
					       Usr_CAN_NOT;
      case Rol_TCH:	// Editing teachers in a course can access to all files
      case Rol_SYS_ADM:
	 return Usr_CAN;
      default:
	 return Usr_CAN_NOT;
     }
  }

/*****************************************************************************/
/******** Check if I have permission to view project documents zone **********/
/*****************************************************************************/

Usr_Can_t Prj_CheckIfICanViewPrjDocs (long PrjCod)
  {
   switch (Gbl.Usrs.Me.Role.Logged)
     {
      case Rol_STD:
      case Rol_NET:
	 return Prj_GetMyRolesInPrj (PrjCod) ? Usr_CAN :	// Am I a member?
					       Usr_CAN_NOT;
      case Rol_TCH:	// Editing teachers in a course can access to all files
      case Rol_SYS_ADM:
         return Usr_CAN;
      default:
         return Usr_CAN_NOT;
     }
  }

/*****************************************************************************/
/******** Check if I have permission to view project assessment zone *********/
/*****************************************************************************/

Usr_Can_t Prj_CheckIfICanViewPrjAss (long PrjCod)
  {
   switch (Gbl.Usrs.Me.Role.Logged)
     {
      case Rol_STD:
      case Rol_NET:
	 return ((Prj_GetMyRolesInPrj (PrjCod) & (1 << Prj_ROLE_TUT |			// Tutor...
	                                          1 << Prj_ROLE_EVL))) ? Usr_CAN :	// ...or evaluator
	                                        			 Usr_CAN_NOT;
      case Rol_TCH:	// Editing teachers in a course can access to all files
      case Rol_SYS_ADM:
         return Usr_CAN;
      default:
         return Usr_CAN_NOT;
     }
  }

/*****************************************************************************/
/********************** Put parameters used in projects **********************/
/*****************************************************************************/

void Prj_PutCurrentPars (const void *Prjs)
  {
   if (Prjs)
      Prj_PutPars (&((struct Prj_Projects *) Prjs)->Filter,
		    ((struct Prj_Projects *) Prjs)->SelectedOrder,
		    ((struct Prj_Projects *) Prjs)->ThisPage,
		    ((struct Prj_Projects *) Prjs)->Prj.PrjCod,
		    ((struct Prj_Projects *) Prjs)->EnUsrCod,
		   Usr_USE_LIST_SELECTED_USERS);
  }

/* The following function is called
   when one or more parameters must be passed explicitely.
   Each parameter is passed only if its value is distinct to default. */

void Prj_PutPars (const struct Prj_Filter *Filter,
                  Prj_Order_t Order,
                  unsigned NumPage,
                  long PrjCod,
                  const char *EncryptedUsrCod,
                  Usr_UseListSelectedUsrs UseListSelectedUsrs)
  {
   /***** Put filter parameters (which projects to show) *****/
   if (Filter->Who != Prj_FILTER_WHO_DEFAULT)
      Usr_PutParWho (Filter->Who);

   if (Filter->RolPrj != ((unsigned) Prj_FILTER_ROLE_UNK_DEFAULT |
			  (unsigned) Prj_FILTER_ROLE_STD_DEFAULT |
	                  (unsigned) Prj_FILTER_ROLE_TUT_DEFAULT |
	                  (unsigned) Prj_FILTER_ROLE_EVL_DEFAULT))
      Prj_PutParRolPrj (Filter->RolPrj);

   if (Filter->Assign != ((unsigned) Prj_FILTER_ASSIGNED_DEFAULT |
	                  (unsigned) Prj_FILTER_NONASSIG_DEFAULT))
      Prj_PutParAssign (Filter->Assign);

   if (Filter->Hidden != ((unsigned) Prj_FILTER_HIDDEN_DEFAULT |
	                  (unsigned) Prj_FILTER_VISIBL_DEFAULT))
      Prj_PutParHidden (Filter->Hidden);

   if (Filter->Faulti != ((unsigned) Prj_FILTER_FAULTY_DEFAULT |
	                  (unsigned) Prj_FILTER_FAULTLESS_DEFAULT))
      Prj_PutParFaulti (Filter->Faulti);

   if (Filter->Review != ((unsigned) Prj_FILTER_UNREVIEWED_DEFAULT |
	                  (unsigned) Prj_FILTER_UNAPPROVED_DEFAULT |
	                  (unsigned) Prj_FILTER_APPROVED_DEFAULT))
      Prj_PutParReview (Filter->Review);

   if (Filter->DptCod != Prj_FILTER_DPT_DEFAULT)
      Prj_PutParFilterDptCod (Filter->DptCod);

   /***** Put order field *****/
   if (Order != Prj_ORDER_DEFAULT)
      Par_PutParUnsigned (NULL,"Order",(unsigned) Order);

   /***** Put number of page *****/
   if (NumPage > 1)
      Pag_PutParPagNum (Pag_PROJECTS,NumPage);

   /***** Put selected project code *****/
   ParCod_PutPar (ParCod_Prj,PrjCod);

   /***** Put another user's code *****/
   if (EncryptedUsrCod)
      if (EncryptedUsrCod[0])
         Usr_PutParOtherUsrCodEncrypted (EncryptedUsrCod);

   /***** Put selected users' codes *****/
   if (Filter->Who == Usr_WHO_SELECTED &&
       UseListSelectedUsrs == Usr_USE_LIST_SELECTED_USERS)
      Usr_PutParSelectedUsrsCods (&Gbl.Usrs.Selected);
  }

/*****************************************************************************/
/*********************** Put hidden params for projects **********************/
/*****************************************************************************/

static void Prj_PutParRolPrj (unsigned RolPrj)
  {
   Par_PutParUnsigned (NULL,Prj_PAR_FILTER_ROL_PRJ_NAME,RolPrj);
  }

static void Prj_PutParAssign (unsigned Assign)
  {
   Par_PutParUnsigned (NULL,Prj_PAR_FILTER_ASG_NON_NAME,Assign);
  }

static void Prj_PutParHidden (unsigned Hidden)
  {
   Par_PutParUnsigned (NULL,Prj_PAR_FILTER_HID_VIS_NAME,Hidden);
  }

static void Prj_PutParFaulti (unsigned Faulti)
  {
   Par_PutParUnsigned (NULL,Prj_PAR_FILTER_FAULTIN_NAME,Faulti);
  }

static void Prj_PutParReview (unsigned Review)
  {
   Par_PutParUnsigned (NULL,Prj_PAR_FILTER_REVIEW_NAME,Review);
  }

static void Prj_PutParFilterDptCod (long DptCod)
  {
   Par_PutParUnsigned (NULL,Prj_PAR_FILTER_DPT_COD_NAME,DptCod);
  }

/*****************************************************************************/
/************* Get parameter with whose users' projects to view **************/
/*****************************************************************************/

static Usr_Who_t Prj_GetParWho (void)
  {
   Usr_Who_t Who;

   /***** Get which users I want to see *****/
   Who = Usr_GetParWho ();

   /***** If parameter Who is unknown, set it to default *****/
   if (Who == Usr_WHO_UNKNOWN)
      Who = Prj_FILTER_WHO_DEFAULT;

   return Who;
  }

/*****************************************************************************/
/*********************** Get hidden params for projects **********************/
/*****************************************************************************/

static unsigned Prj_GetParRolPrj (void)
  {
   return (unsigned)
   Par_GetParUnsignedLong (Prj_PAR_FILTER_ROL_PRJ_NAME,
			   0,
			   (1 << Prj_ROLE_UNK) |
			   (1 << Prj_ROLE_STD) |
			   (1 << Prj_ROLE_TUT) |
			   (1 << Prj_ROLE_EVL),
			   (unsigned) Prj_FILTER_ROLE_UNK_DEFAULT |
			   (unsigned) Prj_FILTER_ROLE_STD_DEFAULT |
			   (unsigned) Prj_FILTER_ROLE_TUT_DEFAULT |
			   (unsigned) Prj_FILTER_ROLE_EVL_DEFAULT);
  }

static unsigned Prj_GetParAssign (void)
  {
   return (unsigned)
   Par_GetParUnsignedLong (Prj_PAR_FILTER_ASG_NON_NAME,
			   0,
			   (1 << Prj_NONASSIG) |
			   (1 << Prj_ASSIGNED),
			   (unsigned) Prj_FILTER_NONASSIG_DEFAULT |
			   (unsigned) Prj_FILTER_ASSIGNED_DEFAULT);
  }

static unsigned Prj_GetParHidden (void)
  {
   return (unsigned)
   Par_GetParUnsignedLong (Prj_PAR_FILTER_HID_VIS_NAME,
			   0,
			   (1 << HidVis_HIDDEN) |
			   (1 << HidVis_VISIBL),
			   (unsigned) Prj_FILTER_HIDDEN_DEFAULT |
			   (unsigned) Prj_FILTER_VISIBL_DEFAULT);
  }

static unsigned Prj_GetParFaulti (void)
  {
   return (unsigned)
   Par_GetParUnsignedLong (Prj_PAR_FILTER_FAULTIN_NAME,
			   0,
			   (1 << Prj_FAULTY) |
			   (1 << Prj_FAULTLESS),
			   (unsigned) Prj_FILTER_FAULTY_DEFAULT |
			   (unsigned) Prj_FILTER_FAULTLESS_DEFAULT);
  }

static unsigned Prj_GetParReview (void)
  {
   return (unsigned)
   Par_GetParUnsignedLong (Prj_PAR_FILTER_REVIEW_NAME,
			   0,
			   (1 << Prj_UNREVIEWED) |
			   (1 << Prj_UNAPPROVED) |
			   (1 << Prj_APPROVED),
			   (unsigned) Prj_FILTER_UNREVIEWED_DEFAULT |
			   (unsigned) Prj_FILTER_UNAPPROVED_DEFAULT |
			   (unsigned) Prj_FILTER_APPROVED_DEFAULT);
  }

static long Prj_GetParFilterDptCod (void)
  {
   return Par_GetParLong (Prj_PAR_FILTER_DPT_COD_NAME);
  }

/*****************************************************************************/
/***************** Get generic parameters to list projects *******************/
/*****************************************************************************/

void Prj_GetPars (struct Prj_Projects *Prjs,
		  Usr_UseListSelectedUsrs UseListSelectedUsrs)
  {
   /***** Get filter (which projects to show) *****/
   Prjs->Filter.Who    = Prj_GetParWho ();
   Prjs->Filter.RolPrj = Prj_GetParRolPrj ();
   Prjs->Filter.Assign = Prj_GetParAssign ();
   Prjs->Filter.Hidden = Prj_GetParHidden ();
   Prjs->Filter.Faulti = Prj_GetParFaulti ();
   Prjs->Filter.Review = Prj_GetParReview ();
   Prjs->Filter.DptCod = Prj_GetParFilterDptCod ();

   /***** Get order and page *****/
   Prjs->SelectedOrder = Prj_GetParPrjOrder ();
   Prjs->ThisPage = Pag_GetParPagNum (Pag_PROJECTS);

   /***** Get selected users *****/
   if (Prjs->Filter.Who == Usr_WHO_SELECTED &&
       UseListSelectedUsrs == Usr_USE_LIST_SELECTED_USERS)
      Usr_GetListsSelectedEncryptedUsrsCods (&Gbl.Usrs.Selected,
					     Usr_GET_LIST_ALL_USRS);
  }

/*****************************************************************************/
/******************* Write header with fields of a project *******************/
/*****************************************************************************/

static void Prj_ShowProjectsHead (struct Prj_Projects *Prjs)
  {
   extern const char *Txt_No_INDEX;
   extern const char *Txt_PROJECT_ORDER_HELP[Prj_NUM_ORDERS];
   extern const char *Txt_PROJECT_ORDER[Prj_NUM_ORDERS];
   Prj_Order_t Order;

   HTM_TR_Begin (NULL);

      /***** Column for number of project *****/
      switch (Prjs->View)
	{
	 case Prj_LIST_PROJECTS:
	    HTM_TH (Txt_No_INDEX,HTM_HEAD_CENTER);
	    break;
	 default:
	    break;
	}

      /***** Column for contextual icons *****/
      switch (Prjs->View)
	{
	 case Prj_LIST_PROJECTS:
            HTM_TH_Span (NULL,HTM_HEAD_CENTER,1,1,"CONTEXT_COL");
	    break;
	 default:
	    break;
	}

      /***** Rest of columns *****/
      for (Order  = (Prj_Order_t) 0;
	   Order <= (Prj_Order_t) (Prj_NUM_ORDERS - 1);
	   Order++)
	{
         HTM_TH_Begin (HTM_HEAD_LEFT);

	    switch (Prjs->View)
	      {
	       case Prj_LIST_PROJECTS:
	       case Prj_VIEW_ONE_PROJECT:
		  Frm_BeginForm (ActSeeAllPrj);
		     Prj_PutPars (&Prjs->Filter,
				  Order,
				  Prjs->ThisPage,
				  -1L,
				  NULL,	// Selected encrypted user code
				  Usr_USE_LIST_SELECTED_USERS);
		     HTM_BUTTON_Submit_Begin (Txt_PROJECT_ORDER_HELP[Order],NULL,
		                              "class=\"BT_LINK\"");
			if (Order == Prjs->SelectedOrder)
			   HTM_U_Begin ();
			HTM_Txt (Txt_PROJECT_ORDER[Order]);
			if (Order == Prjs->SelectedOrder)
			   HTM_U_End ();
		     HTM_BUTTON_End ();
		  Frm_EndForm ();
		  break;
	       default:
		  HTM_Txt (Txt_PROJECT_ORDER[Order]);
		  break;
	      }

	 HTM_TH_End ();
	}

   HTM_TR_End ();
  }

static void Prj_ShowTableAllProjectsHead (void)
  {
   extern const char *Txt_PROJECT_ORDER[Prj_NUM_ORDERS];
   extern const char *Txt_Assigned_QUESTION;
   extern const char *Txt_Number_of_students;
   extern const char *Txt_PROJECT_ROLES_PLURAL_Abc[Prj_NUM_ROLES_IN_PROJECT];
   extern const char *Txt_Proposal;
   extern const char *Txt_Description;
   extern const char *Txt_Required_knowledge;
   extern const char *Txt_Required_materials;
   extern const char *Txt_URL;
   Prj_Order_t Order;
   unsigned NumRoleToShow;

   HTM_TR_Begin (NULL);
      for (Order  = (Prj_Order_t) 0;
	   Order <= (Prj_Order_t) (Prj_NUM_ORDERS - 1);
	   Order++)
	 HTM_TH (Txt_PROJECT_ORDER[Order],HTM_HEAD_LEFT);
      HTM_TH (Txt_Assigned_QUESTION ,HTM_HEAD_LEFT);
      HTM_TH (Txt_Number_of_students,HTM_HEAD_LEFT);
      for (NumRoleToShow = 0;
	   NumRoleToShow < Prj_NUM_ROLES_TO_SHOW;
	   NumRoleToShow++)
	 HTM_TH (Txt_PROJECT_ROLES_PLURAL_Abc[Prj_RolesToShow[NumRoleToShow]],HTM_HEAD_LEFT);
      HTM_TH (Txt_Proposal          ,HTM_HEAD_LEFT);
      HTM_TH (Txt_Description       ,HTM_HEAD_LEFT);
      HTM_TH (Txt_Required_knowledge,HTM_HEAD_LEFT);
      HTM_TH (Txt_Required_materials,HTM_HEAD_LEFT);
      HTM_TH (Txt_URL               ,HTM_HEAD_LEFT);
   HTM_TR_End ();
  }

/*****************************************************************************/
/********************** Check if I can create projects ***********************/
/*****************************************************************************/

static Usr_Can_t Prj_CheckIfICanCreatePrjs (const struct Prj_Projects *Prjs)
  {
   switch (Gbl.Usrs.Me.Role.Logged)
     {
      case Rol_NET:
         return Prjs->Config.NETCanCreate;
      case Rol_TCH:
      case Rol_SYS_ADM:
	 return Usr_CAN;
      default:
	 return Usr_CAN_NOT;
     }
  }

/*****************************************************************************/
/***************** Put contextual icons in list of projects ******************/
/*****************************************************************************/

void Prj_PutIconsListPrjs (const void *Prjs)
  {
   Usr_Can_t ICanConfigAllProjects;

   if (Prjs)
     {
      ICanConfigAllProjects = PrjCfg_CheckIfICanConfig ();

      /***** Put icon to create a new project *****/
      if (Prj_CheckIfICanCreatePrjs ((struct Prj_Projects *) Prjs) == Usr_CAN)
	 Prj_PutIconToCreateNewPrj ((struct Prj_Projects *) Prjs);

      if (((struct Prj_Projects *) Prjs)->Num)
	{
	 /***** Put icon to show all data in a table *****/
	 Prj_PutIconToShowAllData ((struct Prj_Projects *) Prjs);

	 if (ICanConfigAllProjects == Usr_CAN)
	    /****** Put icons to request locking/unlocking edition
		    of all selected projects *******/
	    Prj_PutIconsToLockUnlockAllPrjs ((struct Prj_Projects *) Prjs);
	}

      /***** Put form to go to configuration of projects *****/
      if (ICanConfigAllProjects == Usr_CAN)
	 Ico_PutContextualIconToConfigure (ActCfgPrj,NULL,NULL,NULL);

      /***** Link to get resource link *****/
      Ico_PutContextualIconToGetLink (ActReqLnkPrj,NULL,Prj_PutCurrentPars,Prjs);

      /***** Put icon to show a figure *****/
      Fig_PutIconToShowFigure (Fig_PROJECTS);
     }
  }

/*****************************************************************************/
/********************* Put icon to create a new project **********************/
/*****************************************************************************/

static void Prj_PutIconToCreateNewPrj (struct Prj_Projects *Prjs)
  {
   Prjs->Prj.PrjCod = -1L;
   Ico_PutContextualIconToAdd (ActFrmNewPrj,NULL,Prj_PutCurrentPars,Prjs);
  }

/*****************************************************************************/
/******************** Put button to create a new project *********************/
/*****************************************************************************/

static void Prj_PutIconToShowAllData (struct Prj_Projects *Prjs)
  {
   Lay_PutContextualLinkOnlyIcon (ActSeeTblAllPrj,NULL,
                                  Prj_PutCurrentPars,Prjs,
			          "table.svg",Ico_BLACK);
  }

/*****************************************************************************/
/************* Show a project followed by the list of projects ***************/
/*****************************************************************************/

void Prj_ShowOnePrj (struct Brw_FileBrowser *FileBrowser)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Get project data,
          then show project and (if possible) its file browser *****/
   Prj_AllocMemPrj (&Prjs.Prj);
      Prj_GetPrjDataByCod (&Prjs.Prj);
      Prjs.SelectedPrjCod = Prjs.Prj.PrjCod;
      Prj_ShowBoxWithOnePrj (&Prjs,FileBrowser);
   Prj_FreeMemPrj (&Prjs.Prj);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/*** Show one project and (if possible) a file browser with its documents ****/
/*****************************************************************************/

void Prj_ShowBoxWithOnePrj (struct Prj_Projects *Prjs,
			    struct Brw_FileBrowser *FileBrowser)
  {
   extern const char *Hlp_ASSESSMENT_Projects;
   extern const char *Txt_Project;

   /***** Begin box *****/
   Box_BoxShadowBegin (Prjs->Prj.Title[0] ? Prjs->Prj.Title :
					    Txt_Project,
		       Prj_PutIconsOnePrj,Prjs,
		       Hlp_ASSESSMENT_Projects,Box_NOT_CLOSABLE);

      /***** Show project data *****/
      HTM_FIELDSET_Begin (NULL);
	 HTM_LEGEND (Txt_Project);
	 HTM_TABLE_Begin ("TBL_SCROLL");

	    /***** Table head and project *****/
	    Prjs->View = Prj_VIEW_ONE_PROJECT;
	    Prj_ShowProjectsHead (Prjs);
	    Prj_ShowPrjRow (Prjs);

	 HTM_TABLE_End ();
      HTM_FIELDSET_End ();

      /***** Show project file browsers *****/
      if (Prj_CheckIfICanViewPrjFiles (Prjs->Prj.PrjCod) == Usr_CAN)
	 Brw_ShowFileBrowserProject (Prjs->Prj.PrjCod,FileBrowser);

      /***** Show project rubrics *****/
      if (Gbl.Usrs.Me.Role.Logged == Rol_SYS_ADM)	// TODO: Remove this rectriction when rubrics are finished
         Prj_ShowRubrics (Prjs);

   /***** End box *****/
   Box_BoxEnd ();
  }

/*****************************************************************************/
/****************** Put contextual icons in an assignment ********************/
/*****************************************************************************/

static void Prj_PutIconsOnePrj (const void *Prjs)
  {
   char *Anchor = NULL;

   if (Prjs)
     {
      /***** Set anchor string *****/
      Frm_SetAnchorStr ((long) ((struct Prj_Projects *) Prjs)->NumIndex,&Anchor);

      /***** Icons to remove/edit this project *****/
      Prj_PutIconsToRemEditOnePrj ((struct Prj_Projects *) Prjs,Anchor);

      /***** Free anchor string *****/
      Frm_FreeAnchorStr (&Anchor);
     }
  }

/*****************************************************************************/
/********************** Show print view of one project ***********************/
/*****************************************************************************/

void Prj_PrintOnePrj (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs.Prj);

   /***** Get project data *****/
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);
   Prj_GetPrjDataByCod (&Prjs.Prj);

   /***** Write header *****/
   Lay_WriteHeaderClassPhoto (Hie_CRS,Vie_PRINT);

   /***** Begin table *****/
   HTM_TABLE_BeginWideMarginPadding (2);

      /***** Table head and project *****/
      Prjs.View = Prj_PRINT_ONE_PROJECT;
      Prj_ShowProjectsHead (&Prjs);
      Prj_ShowPrjRow (&Prjs);

   /***** End table *****/
   HTM_TABLE_End ();

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs.Prj);
  }

/*****************************************************************************/
/*********** When listing projects, show one row with one project ************/
/*****************************************************************************/

static void Prj_ShowPrjRow (struct Prj_Projects *Prjs)
  {
   extern const char *HidVis_LabelClass[HidVis_NUM_HIDDEN_VISIBLE];
   extern const char *HidVis_DataClass[HidVis_NUM_HIDDEN_VISIBLE];
   extern const char *Txt_Description;
   extern const char *Txt_Required_knowledge;
   extern const char *Txt_Required_materials;
   static Prj_Warning_t PutWarning[Err_NUM_SUCCESS_OR_ERROR] =
     {
      [Err_SUCCESS] = Prj_DONT_PUT_WARNING,
      [Err_ERROR  ] = Prj_PUT_WARNING,
     };
   struct Prj_Faults Faults;
   static unsigned UniqueId = 0;
   char *Anchor = NULL;

   /***** Set anchor string *****/
   Frm_SetAnchorStr ((long) Prjs->NumIndex,&Anchor);

   /***** Check project faults *****/
   Prj_CheckIfPrjIsFaulty (Prjs->Prj.PrjCod,&Faults);

   /***** First row with main data (dates, title...) *****/
   UniqueId++;
   Prj_ShowFirstRow (Prjs,HidVis_DataClass[Prjs->Prj.Hidden],
		     &Faults,UniqueId,Anchor);

   /***** Data always visible *****/
   Prj_ShowReviewStatus (Prjs,
			 HidVis_LabelClass[Prjs->Prj.Hidden],
			 HidVis_DataClass[Prjs->Prj.Hidden],
			 &Faults,Anchor);
   Prj_ShowAssigned (Prjs,
		     HidVis_LabelClass[Prjs->Prj.Hidden],
		     HidVis_DataClass[Prjs->Prj.Hidden],
		     &Faults);
   Prj_ShowNumStds (Prjs,
		    HidVis_LabelClass[Prjs->Prj.Hidden],
		    HidVis_DataClass[Prjs->Prj.Hidden],
		    &Faults);
   Prj_ShowMembers (Prjs);

   /***** Link to show hidden info *****/
   Prj_PutLinkToShowHiddenInfo (Prjs,UniqueId);

   /***** Hiddeable data ******/
   Prj_ShowProposal (Prjs,
		     HidVis_LabelClass[Prjs->Prj.Hidden],
		     HidVis_DataClass[Prjs->Prj.Hidden],UniqueId);
   Prj_ShowTxtField (Prjs,
		     HidVis_LabelClass[Prjs->Prj.Hidden],
		     HidVis_DataClass[Prjs->Prj.Hidden],"prj_dsc_",UniqueId,
                     Txt_Description,		// Description of the project
                     Prjs->Prj.Description,
                     PutWarning[Faults.Description]);
   Prj_ShowTxtField (Prjs,
		     HidVis_LabelClass[Prjs->Prj.Hidden],
		     HidVis_DataClass[Prjs->Prj.Hidden],"prj_knw_",UniqueId,
                     Txt_Required_knowledge,	// Required knowledge
                     Prjs->Prj.Knowledge,
		     Prj_DONT_PUT_WARNING);
   Prj_ShowTxtField (Prjs,
		     HidVis_LabelClass[Prjs->Prj.Hidden],
		     HidVis_DataClass[Prjs->Prj.Hidden],"prj_mtr_",UniqueId,
                     Txt_Required_materials,	// Required materials
                     Prjs->Prj.Materials,
		     Prj_DONT_PUT_WARNING);
   Prj_ShowURL (Prjs,
	        HidVis_LabelClass[Prjs->Prj.Hidden],
	        HidVis_DataClass[Prjs->Prj.Hidden],"prj_url_",UniqueId);

   /***** Free anchor string *****/
   Frm_FreeAnchorStr (&Anchor);
  }

/*****************************************************************************/
/** When listing a project, show first row with main data (dates, title...) **/
/*****************************************************************************/

static void Prj_ShowFirstRow (struct Prj_Projects *Prjs,
                              const char *ClassData,
                              const struct Prj_Faults *Faults,
                              unsigned UniqueId,
                              const char *Anchor)
  {
   extern const char *HidVis_DateBlueClass[HidVis_NUM_HIDDEN_VISIBLE];
   extern const char *HidVis_TitleClass[HidVis_NUM_HIDDEN_VISIBLE];
   Lay_Highlight_t HighlightRow = Prjs->Prj.PrjCod == Prjs->SelectedPrjCod ? Lay_HIGHLIGHT :
									     Lay_DONT_HIGHLIGHT;
   char *Id;

   /***** Write first row of data of this project *****/
   switch (Prjs->View)
     {
      case Prj_LIST_PROJECTS:
	 HTM_TR_Begin ("class=\"%s\"",The_GetColorRowsHighlight (HighlightRow));
	 break;
      default:
	 HTM_TR_Begin ("NULL");
	 break;
     }

      /* Number of project */
      switch (Prjs->View)
	{
	 case Prj_LIST_PROJECTS:
	    HTM_TD_Begin ("rowspan=\"4\" class=\"RT BIG_INDEX_%s\"",
	                  The_GetSuffix ());
	       HTM_Unsigned (Prjs->NumIndex);
	       if (Faults->Prj == Err_ERROR)
		 {
		  HTM_BR ();
		  Prj_PutWarningIcon ();
		 }
	    HTM_TD_End ();
	    break;
	 default:
	    break;
	}

      /* Forms to remove/edit this project */
      switch (Prjs->View)
	{
	 case Prj_LIST_PROJECTS:
	    HTM_TD_Begin ("rowspan=\"4\" class=\"CONTEXT_COL\"");
	       Prj_PutIconsToRemEditOnePrj (Prjs,Anchor);
	    HTM_TD_End ();
	    break;
	 default:
	    break;
	}

      /* Creation date/time */
      if (asprintf (&Id,"prj_creat_%u",UniqueId) < 0)
	 Err_NotEnoughMemoryExit ();
      HTM_TD_Begin ("id=\"%s\" class=\"LT %s_%s\"",Id,
		    HidVis_DateBlueClass[Prjs->Prj.Hidden],The_GetSuffix ());
	 Dat_WriteLocalDateHMSFromUTC (Id,Prjs->Prj.CreatTime,
				       Gbl.Prefs.DateFormat,Dat_SEPARATOR_BREAK,
				       Dat_WRITE_TODAY |
				       Dat_WRITE_DATE_ON_SAME_DAY |
				       Dat_WRITE_WEEK_DAY |
				       Dat_WRITE_HOUR |
				       Dat_WRITE_MINUTE |
				       Dat_WRITE_SECOND);
      HTM_TD_End ();
      free (Id);

      /* Modification date/time */
      UniqueId++;
      if (asprintf (&Id,"prj_modif_%u",UniqueId) < 0)
	 Err_NotEnoughMemoryExit ();
      HTM_TD_Begin ("id=\"%s\" class=\"LT %s_%s\"",Id,
		    HidVis_DateBlueClass[Prjs->Prj.Hidden],The_GetSuffix ());
	 Dat_WriteLocalDateHMSFromUTC (Id,Prjs->Prj.ModifTime,
				       Gbl.Prefs.DateFormat,Dat_SEPARATOR_BREAK,
				       Dat_WRITE_TODAY |
				       Dat_WRITE_DATE_ON_SAME_DAY |
				       Dat_WRITE_WEEK_DAY |
				       Dat_WRITE_HOUR |
				       Dat_WRITE_MINUTE |
				       Dat_WRITE_SECOND);
      HTM_TD_End ();
      free (Id);

      /* Project title */
      HTM_TD_Begin ("class=\"LT\"");
	 HTM_ARTICLE_Begin (Anchor);
	    if (Prjs->Prj.Title[0])
	      {
	       Frm_BeginForm (ActSeeOnePrj);
		  Prj_PutCurrentPars (Prjs);
		  HTM_BUTTON_Submit_Begin (Act_GetActTxt (ActSeeOnePrj),NULL,
					   "class=\"LT BT_LINK %s_%s\"",
					   HidVis_TitleClass[Prjs->Prj.Hidden],
					   The_GetSuffix ());
		     HTM_Txt (Prjs->Prj.Title);
		  HTM_BUTTON_End ();
	       Frm_EndForm ();
	      }
	    if (Faults->Title == Err_ERROR)
	       Prj_PutWarningIcon ();
	 HTM_ARTICLE_End ();
      HTM_TD_End ();

      /* Department */
      Prj_ShowPrjDpt (Prjs,ClassData);

   HTM_TR_End ();
  }

/*****************************************************************************/
/********** When listing a project, show first row with department ***********/
/*****************************************************************************/

static void Prj_ShowPrjDpt (const struct Prj_Projects *Prjs,
                            const char *ClassData)
  {
   struct Dpt_Department Dpt;
   bool PutLinkToDpt;

   /***** Get data of department *****/
   Dpt.DptCod = Prjs->Prj.DptCod;
   Dpt_GetDptDataByCod (&Dpt);

   /***** Show department *****/
   PutLinkToDpt = (Dpt.WWW[0] &&
	           (Prjs->View == Prj_LIST_PROJECTS ||
	            Prjs->View == Prj_VIEW_ONE_PROJECT));

   HTM_TD_Begin ("class=\"LT %s_%s\"",
		 ClassData,The_GetSuffix ());

      if (PutLinkToDpt)
	 HTM_A_Begin ("href=\"%s\" target=\"_blank\" class=\"%s_%s\"",
		      Dpt.WWW,ClassData,The_GetSuffix ());
      HTM_Txt (Dpt.FullName);
      if (PutLinkToDpt)
	 HTM_A_End ();

   HTM_TD_End ();
  }

/*****************************************************************************/
/********* When listing a project, show one row with review status ***********/
/*****************************************************************************/

static void Prj_ShowReviewStatus (struct Prj_Projects *Prjs,
                                  const char *ClassLabel,
                                  const char *ClassData,
                                  const struct Prj_Faults *Faults,
                                  const char *Anchor)
  {
   extern const char *Txt_Review;
   extern const char *Txt_PROJECT_REVIEW_SINGUL[Prj_NUM_REVIEW_STATUS];
   extern const char *Txt_Comments;
   static Frm_PutForm_t PutFormIfICanReview[Usr_NUM_CAN] =
     {
      [Usr_CAN_NOT] = Frm_DONT_PUT_FORM,
      [Usr_CAN    ] = Frm_PUT_FORM,
     };
   Lay_Highlight_t HighlightRow = Prjs->Prj.PrjCod == Prjs->SelectedPrjCod ? Lay_HIGHLIGHT :
									     Lay_DONT_HIGHLIGHT;
   Frm_PutForm_t PutForm;
   static unsigned UniqueId = 0;
   char *Id;

   /***** Check if put form to change review *****/
   switch (Prjs->View)
     {
      case Prj_PRINT_ONE_PROJECT:
	 PutForm = Frm_DONT_PUT_FORM;
	 break;
      default:
	 PutForm = PutFormIfICanReview[Prj_CheckIfICanReviewProjects ()];
	 break;
     }

   switch (Prjs->View)
     {
      case Prj_LIST_PROJECTS:
	 HTM_TR_Begin ("class=\"%s\"",The_GetColorRowsHighlight (HighlightRow));
	 break;
      default:
	 HTM_TR_Begin (NULL);
	 break;
     }

      HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",ClassLabel,The_GetSuffix ());
	 HTM_Txt (Txt_Review); HTM_Colon ();
      HTM_TD_End ();

      HTM_TD_Begin ("colspan=\"2\" class=\"LT %s_%s\"",ClassData,The_GetSuffix ());

	 switch (PutForm)
	   {
	    case Frm_DONT_PUT_FORM:
	       HTM_Txt (Txt_PROJECT_REVIEW_SINGUL[Prjs->Prj.Review.Status]);
	       break;
	    case Frm_PUT_FORM:
	       /***** Begin form to change review status and text *****/
	       Frm_BeginFormAnchor (ActChgPrjRev,Anchor);
		  Prj_PutCurrentPars (Prjs);

		  /***** Selector to change review status *****/
		  Prj_PutSelectorReviewStatus (Prjs);
	       break;
	   }

	 HTM_NBSP ();
	 Ico_PutIconOff (ReviewIcon[Prjs->Prj.Review.Status].Icon,
			 ReviewIcon[Prjs->Prj.Review.Status].Color,
			 Txt_PROJECT_REVIEW_SINGUL[Prjs->Prj.Review.Status]);

	 /***** Show warning icon depending on review status *****/
	 if (Faults->ReviewStatus == Err_ERROR)
	    Prj_PutWarningIcon ();

	 if (Prjs->Prj.Review.Status != Prj_UNREVIEWED)
	   {
	    /***** Revision time *****/
	    HTM_NBSP ();
	    UniqueId++;
	    if (asprintf (&Id,"prj_date_%u",UniqueId) < 0)
	       Err_NotEnoughMemoryExit ();
	    HTM_DIV_Begin ("id=\"%s\" class=\"PRJ_DATE\"",Id);
	       Dat_WriteLocalDateHMSFromUTC (Id,Prjs->Prj.Review.Time,
					     Gbl.Prefs.DateFormat,Dat_SEPARATOR_COMMA,
					     Dat_WRITE_TODAY |
					     Dat_WRITE_DATE_ON_SAME_DAY |
					     Dat_WRITE_HOUR |
					     Dat_WRITE_MINUTE);
	    HTM_DIV_End ();
	    free (Id);
	   }

	 /***** Show warning icon depending on modify time *****/
	 if (Faults->ModifTime == Err_ERROR)
	    Prj_PutWarningIcon ();

	 /***** Revision text *****/
	 switch (PutForm)
	   {
	    case Frm_DONT_PUT_FORM:
	       if (Prjs->Prj.Review.Txt[0])
		 {
		  /* Change text format */
		  Str_ChangeFormat (Str_FROM_HTML,Str_TO_RIGOROUS_HTML,
				    Prjs->Prj.Review.Txt,Cns_MAX_BYTES_TEXT,
				    Str_DONT_REMOVE_SPACES);
		  switch (Prjs->View)
		    {
		     case Prj_PRINT_ONE_PROJECT:
			break;
		     default:
			ALn_InsertLinks (Prjs->Prj.Review.Txt,Cns_MAX_BYTES_TEXT,60);	// Insert links
			break;
		    }

		  /* Show text */
		  HTM_BR ();
		  HTM_Txt (Prjs->Prj.Review.Txt);
		 }
	       break;
	    case Frm_PUT_FORM:
		  /* Show text form */
		  HTM_BR ();
		  HTM_TEXTAREA_Begin (HTM_NO_ATTR,
				      "name=\"ReviewTxt\" rows=\"2\""
				      " class=\"Frm_C2_INPUT INPUT_%s\""
				      " placeholder=\"%s&hellip;\""
				      " onchange=\"unhideElement('prj_rev_%ld');return false;\"",
				      The_GetSuffix (),Txt_Comments,
				      Prjs->Prj.PrjCod);
		     HTM_Txt (Prjs->Prj.Review.Txt);
		  HTM_TEXTAREA_End ();

		  /* Button to save changes.
		     Initially hidden, is shown when clicking on selector or text */
		  HTM_DIV_Begin ("id=\"prj_rev_%ld\" style=\"display:none;\"",
				 Prjs->Prj.PrjCod);
		     Btn_PutButtonInline (Btn_SAVE_CHANGES);
		  HTM_DIV_End ();

	       /* End form */
	       Frm_EndForm ();
	       break;
	   }

      HTM_TD_End ();

   HTM_TR_End ();
  }

/*****************************************************************************/
/******************** Form to lock/unlock project edition ********************/
/*****************************************************************************/

static void Prj_PutSelectorReviewStatus (struct Prj_Projects *Prjs)
  {
   extern const char *Txt_PROJECT_REVIEW_SINGUL[Prj_NUM_REVIEW_STATUS];
   Prj_ReviewStatus_t ReviewStatus;
   unsigned ReviewStatusUnsigned;
   char *FuncOnChange;

   /* Selector for review status */
   if (asprintf (&FuncOnChange,"unhideElement('prj_rev_%ld');",Prjs->Prj.PrjCod) < 0)
      Err_NotEnoughMemoryExit ();
   HTM_SELECT_Begin (HTM_NO_ATTR,FuncOnChange,
		     "id=\"ReviewStatus\" name=\"ReviewStatus\""
		     " class=\"Frm_C2_INPUT INPUT_%s\"",The_GetSuffix ());
   free (FuncOnChange);
      for (ReviewStatus  = (Prj_ReviewStatus_t) 0;
	   ReviewStatus <= (Prj_ReviewStatus_t) (Prj_NUM_REVIEW_STATUS - 1);
	   ReviewStatus++)
	{
	 ReviewStatusUnsigned = (unsigned) ReviewStatus;
	 HTM_OPTION (HTM_Type_UNSIGNED,&ReviewStatusUnsigned,
		     ReviewStatus == Prjs->Prj.Review.Status ? HTM_SELECTED :
								   HTM_NO_ATTR,
		     "%s",Txt_PROJECT_REVIEW_SINGUL[ReviewStatus]);
	}
   HTM_SELECT_End ();
  }

/*****************************************************************************/
/**************************** Can I review projects? *************************/
/*****************************************************************************/

static Usr_Can_t Prj_CheckIfICanReviewProjects (void)
  {
   static Usr_Can_t ICanReviewProjects[Rol_NUM_ROLES] =
     {
      [Rol_TCH    ] = Usr_CAN,
      [Rol_SYS_ADM] = Usr_CAN,
     };

   return ICanReviewProjects[Gbl.Usrs.Me.Role.Logged];
  }

/*****************************************************************************/
/******** When listing a project, show one row with assigned status **********/
/*****************************************************************************/

static void Prj_ShowAssigned (const struct Prj_Projects *Prjs,
                              const char *ClassLabel,
                              const char *ClassData,
                              const struct Prj_Faults *Faults)
  {
   extern const char *Txt_Assigned_QUESTION;
   extern const char *Txt_PROJECT_NONASSIGNED_ASSIGNED_SINGUL[Prj_NUM_ASSIGNED];
   Lay_Highlight_t HighlightRow = Prjs->Prj.PrjCod == Prjs->SelectedPrjCod ? Lay_HIGHLIGHT :
									     Lay_DONT_HIGHLIGHT;

   switch (Prjs->View)
     {
      case Prj_LIST_PROJECTS:
	 HTM_TR_Begin ("class=\"%s\"",The_GetColorRowsHighlight (HighlightRow));
	 break;
      default:
	 HTM_TR_Begin (NULL);
	 break;
     }

      HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",ClassLabel,The_GetSuffix ());
	 HTM_Txt (Txt_Assigned_QUESTION); HTM_Colon ();
      HTM_TD_End ();

      HTM_TD_Begin ("colspan=\"2\" class=\"LT %s_%s\"",ClassData,The_GetSuffix ());

	 HTM_Txt (*Prj_Assigned[Prjs->Prj.Assigned].Txt);
	 HTM_NBSP ();
	 Ico_PutIconOff (AssignedNonassigIcon[Prjs->Prj.Assigned],Ico_BLACK,
			 Txt_PROJECT_NONASSIGNED_ASSIGNED_SINGUL[Prjs->Prj.Assigned]);

	 if (Faults->Assigned == Err_ERROR)
	    Prj_PutWarningIcon ();

      HTM_TD_End ();

   HTM_TR_End ();
  }

/*****************************************************************************/
/******* When listing a project, show one row with number of students ********/
/*****************************************************************************/

static void Prj_ShowNumStds (const struct Prj_Projects *Prjs,
                             const char *ClassLabel,
                             const char *ClassData,
                             const struct Prj_Faults *Faults)
  {
   extern const char *Txt_Number_of_students;
   Lay_Highlight_t HighlightRow = Prjs->Prj.PrjCod == Prjs->SelectedPrjCod ? Lay_HIGHLIGHT :
									     Lay_DONT_HIGHLIGHT;

   switch (Prjs->View)
     {
      case Prj_LIST_PROJECTS:
	 HTM_TR_Begin ("class=\"%s\"",The_GetColorRowsHighlight (HighlightRow));
	 break;
      default:
	 HTM_TR_Begin (NULL);
	 break;
     }

      HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",ClassLabel,The_GetSuffix ());
	 HTM_Txt (Txt_Number_of_students); HTM_Colon ();
      HTM_TD_End ();

      HTM_TD_Begin ("colspan=\"2\" class=\"LT %s_%s\"",ClassData,The_GetSuffix ());
	 HTM_Unsigned (Prjs->Prj.NumStds);
	 if (Faults->NumStds == Err_ERROR)
	    Prj_PutWarningIcon ();
      HTM_TD_End ();

   HTM_TR_End ();
  }

/*****************************************************************************/
/****** When listing a project, show several rows with projects members ******/
/*****************************************************************************/

static void Prj_ShowMembers (struct Prj_Projects *Prjs)
  {
   unsigned NumRoleToShow;

   for (NumRoleToShow = 0;
	NumRoleToShow < Prj_NUM_ROLES_TO_SHOW;
	NumRoleToShow++)
      Prj_ShowProjectMembersWithARole (Prjs,Prj_RolesToShow[NumRoleToShow]);
  }

/*****************************************************************************/
/*** When listing a project, show one row with projects members with a role **/
/*****************************************************************************/

static void Prj_ShowProjectMembersWithARole (struct Prj_Projects *Prjs,
                                             Prj_RoleInProject_t RoleInPrj)
  {
   extern const char *HidVis_LabelClass[HidVis_NUM_HIDDEN_VISIBLE];
   extern const char *HidVis_DataClass[HidVis_NUM_HIDDEN_VISIBLE];
   extern const char *HidVis_MsgClass[HidVis_NUM_HIDDEN_VISIBLE];
   extern const char *Txt_PROJECT_ROLES_SINGUL_Abc[Prj_NUM_ROLES_IN_PROJECT];
   extern const char *Txt_PROJECT_ROLES_PLURAL_Abc[Prj_NUM_ROLES_IN_PROJECT];
   static Act_Action_t ActionReqRemUsr[Prj_NUM_ROLES_IN_PROJECT] =
     {
      [Prj_ROLE_UNK] = ActUnk,		// Unknown
      [Prj_ROLE_STD] = ActReqRemStdPrj,	// Student
      [Prj_ROLE_TUT] = ActReqRemTutPrj,	// Tutor
      [Prj_ROLE_EVL] = ActReqRemEvlPrj,	// Evaluator
     };
   static Act_Action_t ActionReqAddUsr[Prj_NUM_ROLES_IN_PROJECT] =
     {
      [Prj_ROLE_UNK] = ActUnk,		// Unknown
      [Prj_ROLE_STD] = ActReqAddStdPrj,	// Student
      [Prj_ROLE_TUT] = ActReqAddTutPrj,	// Tutor
      [Prj_ROLE_EVL] = ActReqAddEvlPrj,	// Evaluator
     };
   static const char *ClassPhoto[PhoSha_NUM_SHAPES] =
     {
      [PhoSha_SHAPE_CIRCLE   ] = "PHOTOC21x28",
      [PhoSha_SHAPE_ELLIPSE  ] = "PHOTOE21x28",
      [PhoSha_SHAPE_OVAL     ] = "PHOTOO21x28",
      [PhoSha_SHAPE_RECTANGLE] = "PHOTOR21x28",
     };
   Lay_Highlight_t HighlightRow = Prjs->Prj.PrjCod == Prjs->SelectedPrjCod ? Lay_HIGHLIGHT :
									     Lay_DONT_HIGHLIGHT;
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   struct Usr_Data UsrDat;
   unsigned NumUsr;
   unsigned NumUsrs;

   /***** Get users in project from database *****/
   NumUsrs = Prj_DB_GetUsrsInPrj (&mysql_res,Prjs->Prj.PrjCod,RoleInPrj);

   if (NumUsrs || Prjs->View == Prj_EDIT_ONE_PROJECT)	// Show row
     {
      /***** Initialize structure with user's data *****/
      Usr_UsrDataConstructor (&UsrDat);

      /***** Begin row with label and listing of users *****/
      switch (Prjs->View)
	{
	 case Prj_LIST_PROJECTS:
	    HTM_TR_Begin ("class=\"%s\"",The_GetColorRowsHighlight (HighlightRow));
	    break;
	 default:
	    HTM_TR_Begin (NULL);
	    break;
	}

	 /* Column for label */
	 switch (Prjs->View)
	   {
	    case Prj_LIST_PROJECTS:
	       HTM_TD_Begin ("colspan=\"4\" class=\"RT %s_%s\"",
			     HidVis_LabelClass[Prjs->Prj.Hidden],The_GetSuffix ());
		  HTM_Txt (NumUsrs == 1 ? Txt_PROJECT_ROLES_SINGUL_Abc[RoleInPrj] :
					  Txt_PROJECT_ROLES_PLURAL_Abc[RoleInPrj]);
		  HTM_Colon ();
	       break;
	    case Prj_VIEW_ONE_PROJECT:
	    case Prj_PRINT_ONE_PROJECT:
	       HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",
			     HidVis_LabelClass[Prjs->Prj.Hidden],The_GetSuffix ());
		  HTM_Txt (NumUsrs == 1 ? Txt_PROJECT_ROLES_SINGUL_Abc[RoleInPrj] :
					  Txt_PROJECT_ROLES_PLURAL_Abc[RoleInPrj]);
		  HTM_Colon ();
	       break;
	    case Prj_EDIT_ONE_PROJECT:
	       HTM_TD_Begin ("class=\"RT %s_%s\"",
			     HidVis_LabelClass[Prjs->Prj.Hidden],The_GetSuffix ());
		  HTM_Txt (Txt_PROJECT_ROLES_PLURAL_Abc[RoleInPrj]);
		  HTM_Colon ();
	       break;
	   }
	 HTM_TD_End ();

	 /* Begin column with list of users */
	 switch (Prjs->View)
	   {
	    case Prj_EDIT_ONE_PROJECT:
	       HTM_TD_Begin ("colspan=\"2\" class=\"LT DAT_%s\"",
	                     The_GetSuffix ());
	       break;
	    default:
	       HTM_TD_Begin ("colspan=\"2\" class=\"LT %s_%s\"",
			     HidVis_DataClass[Prjs->Prj.Hidden],
			     The_GetSuffix ());
	       break;
	   }

	    /***** Begin table with all members with this role *****/
	    HTM_TABLE_BeginPadding (2);

	       /***** Write users *****/
	       for (NumUsr = 0;
		    NumUsr < NumUsrs;
		    NumUsr++)
		 {
		  /* Get user's code */
		  row = mysql_fetch_row (mysql_res);
		  UsrDat.UsrCod = Str_ConvertStrCodToLongCod (row[0]);

		  /* Get user's data */
		  if (Usr_ChkUsrCodAndGetAllUsrDataFromUsrCod (&UsrDat,
							       Usr_DONT_GET_PREFS,
							       Usr_DONT_GET_ROLE_IN_CRS) == Exi_EXISTS)
		    {
		     /* Begin row for this user */
		     HTM_TR_Begin (NULL);

			/* Icon to remove user */
			if (Prjs->View == Prj_EDIT_ONE_PROJECT)
			  {
			   HTM_TD_Begin ("class=\"PRJ_MEMBER_ICO\"");
			      Prjs->EnUsrCod = UsrDat.EnUsrCod;	// Used as parameter
			      Ico_PutContextualIconToRemove (ActionReqRemUsr[RoleInPrj],NULL,
							     Prj_PutCurrentPars,Prjs);
			      Prjs->EnUsrCod = NULL;
			   HTM_TD_End ();
			  }

			/* Put user's photo */
			HTM_TD_Begin ("class=\"PRJ_MEMBER_PHO\"");
			   Pho_ShowUsrPhotoIfAllowed (&UsrDat,
			                              ClassPhoto[Gbl.Prefs.PhotoShape],
			                              Pho_ZOOM);
			HTM_TD_End ();

			/* Write user's name */
			HTM_TD_Begin ("class=\"LM %s_%s\"",
				      HidVis_MsgClass[Prjs->Prj.Hidden],
			              The_GetSuffix ());
			   HTM_Txt (UsrDat.FullName);
			HTM_TD_End ();

		     /* End row for this user */
		     HTM_TR_End ();
		    }
		 }

	       /***** Row to add a new user *****/
	       switch (Prjs->View)
		 {
		  case Prj_EDIT_ONE_PROJECT:
		     HTM_TR_Begin (NULL);
			HTM_TD_Begin ("class=\"PRJ_MEMBER_ICO\"");
			   Ico_PutContextualIconToAdd (ActionReqAddUsr[RoleInPrj],NULL,
						       Prj_PutCurrentPars,Prjs);
			HTM_TD_End ();

			HTM_TD_Begin ("class=\"PRJ_MEMBER_PHO\"");	// Column for photo
			HTM_TD_End ();

			HTM_TD_Begin ("class=\"LM MSG_AUT_%s\"",	// Column for name
			              The_GetSuffix ());
			HTM_TD_End ();

		     HTM_TR_End ();
		     break;
		  default:
		     break;
		 }

	    /***** End table with all members with this role *****/
	    HTM_TABLE_End ();

	 /***** End row with label and listing of users *****/
	 HTM_TD_End ();
      HTM_TR_End ();

      /***** Free memory used for user's data *****/
      Usr_UsrDataDestructor (&UsrDat);
     }

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/***** When listing a project, show one row with link to show hidden info ****/
/*****************************************************************************/

static void Prj_PutLinkToShowHiddenInfo (const struct Prj_Projects *Prjs,
                                         unsigned UniqueId)
  {
   extern const char *Txt_See_more;
   extern const char *Txt_See_less;

   switch (Prjs->View)
     {
      case Prj_LIST_PROJECTS:
	 HTM_TR_Begin ("id=\"prj_exp_%u\" class=\"%s\"",
		       UniqueId,The_GetColorRows ());
	    HTM_TD_Begin ("colspan=\"6\" class=\"CM\"");
	       Prj_PutIconToTogglePrj (UniqueId,"angle-down.svg",Txt_See_more);
	    HTM_TD_End ();
	 HTM_TR_End ();

	 HTM_TR_Begin ("id=\"prj_con_%u\" class=\"%s\" style=\"display:none;\"",
		       UniqueId,The_GetColorRows ());
	    HTM_TD_Begin ("colspan=\"6\" class=\"CM\"");
	       Prj_PutIconToTogglePrj (UniqueId,"angle-up.svg",Txt_See_less);
	    HTM_TD_End ();
	 HTM_TR_End ();
	 break;
      case Prj_VIEW_ONE_PROJECT:
	 HTM_TR_Begin ("id=\"prj_exp_%u\"",UniqueId);
	    HTM_TD_Begin ("colspan=\"5\" class=\"CM\"");
	       Prj_PutIconToTogglePrj (UniqueId,"angle-down.svg",Txt_See_more);
	    HTM_TD_End ();
	 HTM_TR_End ();

	 HTM_TR_Begin ("id=\"prj_con_%u\" style=\"display:none;\"",UniqueId);
	    HTM_TD_Begin ("colspan=\"5\" class=\"CM\"");
	       Prj_PutIconToTogglePrj (UniqueId,"angle-up.svg",Txt_See_less);
	    HTM_TD_End ();
	 HTM_TR_End ();
	 break;
      default:
	 break;
     }
  }

/*****************************************************************************/
/********* When listing a project, show one row with type of proposal ********/
/*****************************************************************************/

static void Prj_ShowProposal (const struct Prj_Projects *Prjs,
                              const char *ClassLabel,
                              const char *ClassData,
                              unsigned UniqueId)
  {
   extern const char *Txt_Proposal;
   extern const char *Txt_PROJECT_STATUS[Prj_NUM_PROPOSAL_TYPES];

   switch (Prjs->View)
     {
      case Prj_LIST_PROJECTS:
	 HTM_TR_Begin ("id=\"prj_pro_%u\" class=\"%s\""
		       " style=\"display:none;\"",UniqueId,The_GetColorRows ());
	    HTM_TD_Begin ("colspan=\"4\" class=\"RT %s_%s\"",
			  ClassLabel,The_GetSuffix ());
	 break;
      case Prj_VIEW_ONE_PROJECT:
	 HTM_TR_Begin ("id=\"prj_pro_%u\" style=\"display:none;\"",UniqueId);
	    HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",
	                  ClassLabel,The_GetSuffix ());
	 break;
      default:
	 HTM_TR_Begin (NULL);
	    HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",
	                  ClassLabel,The_GetSuffix ());
	 break;
     }
	 HTM_Txt (Txt_Proposal); HTM_Colon ();
      HTM_TD_End ();

      HTM_TD_Begin ("colspan=\"2\" class=\"LT %s_%s\"",ClassData,The_GetSuffix ());
	 HTM_Txt (Txt_PROJECT_STATUS[Prjs->Prj.Proposal]);
      HTM_TD_End ();

   HTM_TR_End ();
  }

/*****************************************************************************/
/********** When listing a project, show one row with a text field ***********/
/*****************************************************************************/

static void Prj_ShowTxtField (const struct Prj_Projects *Prjs,
                              const char *ClassLabel,
                              const char *ClassData,
                              const char *id,unsigned UniqueId,
                              const char *Label,char *TxtField,
			      Prj_Warning_t Warning)
  {
   /***** Label *****/
   switch (Prjs->View)
     {
      case Prj_LIST_PROJECTS:
	 HTM_TR_Begin ("id=\"%s%u\" class=\"%s\" style=\"display:none;\"",
		       id,UniqueId,The_GetColorRows ());
	    HTM_TD_Begin ("colspan=\"4\" class=\"RT %s_%s\"",
	                  ClassLabel,The_GetSuffix ());
	 break;
      case Prj_VIEW_ONE_PROJECT:
	 HTM_TR_Begin ("id=\"%s%u\" style=\"display:none;\"",id,UniqueId);
	    HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",
	                  ClassLabel,The_GetSuffix ());
	 break;
      case Prj_PRINT_ONE_PROJECT:
	 HTM_TR_Begin (NULL);
	    HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",
	                  ClassLabel,The_GetSuffix ());
	 break;
      default:
	 // Not applicable
	 break;
     }
	 HTM_Txt (Label); HTM_Colon ();
      HTM_TD_End ();

      /***** Change text format *****/
      Str_ChangeFormat (Str_FROM_HTML,Str_TO_RIGOROUS_HTML,
			TxtField,Cns_MAX_BYTES_TEXT,Str_DONT_REMOVE_SPACES);
      switch (Prjs->View)
	{
	 case Prj_LIST_PROJECTS:
	 case Prj_VIEW_ONE_PROJECT:
	    ALn_InsertLinks (TxtField,Cns_MAX_BYTES_TEXT,60);	// Insert links
	    break;
	 default:
	    break;
	}

      /***** Text *****/
      HTM_TD_Begin ("colspan=\"2\" class=\"LT %s_%s\"",ClassData,The_GetSuffix ());
	 HTM_Txt (TxtField);
	 if (Warning == Prj_PUT_WARNING)
	    Prj_PutWarningIcon ();
      HTM_TD_End ();

   HTM_TR_End ();
  }

/*****************************************************************************/
/************** When listing a project, show one row with URL ****************/
/*****************************************************************************/

static void Prj_ShowURL (const struct Prj_Projects *Prjs,
                         const char *ClassLabel,
                         const char *ClassData,
                         const char *id,unsigned UniqueId)
  {
   extern const char *Txt_URL;
   bool PutLinkToURL = (Prjs->Prj.URL[0] &&
	                (Prjs->View == Prj_LIST_PROJECTS ||
	                 Prjs->View == Prj_VIEW_ONE_PROJECT));

   /***** Write row with label and text *****/
   switch (Prjs->View)
     {
      case Prj_LIST_PROJECTS:
	 HTM_TR_Begin ("id=\"%s%u\" class=\"%s\" style=\"display:none;\"",
		       id,UniqueId,The_GetColorRows ());
	    HTM_TD_Begin ("colspan=\"4\" class=\"RT %s_%s\"",
	                  ClassLabel,The_GetSuffix ());
	 break;
      case Prj_VIEW_ONE_PROJECT:
	 HTM_TR_Begin ("id=\"%s%u\" style=\"display:none;\"",id,UniqueId);
	    HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",
	                  ClassLabel,The_GetSuffix ());
	 break;
      case Prj_PRINT_ONE_PROJECT:
	 HTM_TR_Begin (NULL);
	    HTM_TD_Begin ("colspan=\"2\" class=\"RT %s_%s\"",
	                  ClassLabel,The_GetSuffix ());
	 break;
      default:
	 // Not applicable
	 break;
     }
	 HTM_Txt (Txt_URL); HTM_Colon ();
      HTM_TD_End ();

      HTM_TD_Begin ("colspan=\"2\" class=\"LT %s_%s\"",ClassData,The_GetSuffix ());

	 if (PutLinkToURL)
	    HTM_A_Begin ("href=\"%s\" target=\"_blank\"",Prjs->Prj.URL);
	 HTM_Txt (Prjs->Prj.URL);
	 if (PutLinkToURL)
	    HTM_A_End ();

      HTM_TD_End ();

   HTM_TR_End ();
  }

/*****************************************************************************/
/********************** Check if a project has faults ************************/
/*****************************************************************************/

static void Prj_CheckIfPrjIsFaulty (long PrjCod,struct Prj_Faults *Faults)
  {
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   bool IsAssigned;
   bool HasTitle;
   bool HasDescription;
   bool IsUnapproved;
   bool ModifiedAfterReview;
   unsigned NumProposedStds;
   unsigned NumStdsRegisteredInPrj;

   /***** Reset faults *****/
   Faults->Title       =
   Faults->Description =
   Faults->NumStds     =
   Faults->Assigned    = Err_SUCCESS;

   /***** Get some project date and check faults ****/
   if (PrjCod > 0)
     {
      /***** Query database *****/
      if (Prj_DB_GetPrjDataToCheckFaults (&mysql_res,PrjCod) == Exi_EXISTS)	// Project found...
	{
         /***** Get some data of project *****/
	 /* Get row */
	 row = mysql_fetch_row (mysql_res);

	 /* Get if project is assigned or not (row[0]) */
	 IsAssigned = (row[0][0] != '0');

	 /* Get number of proposed students (row[1]) */
	 NumProposedStds = Str_ConvertStrToUnsigned (row[1]);

	 /* Get if title is not empty (row[2])
	    and if description is not empty (row[3]) */
	 HasTitle       = (row[2][0] != '0');
	 HasDescription = (row[3][0] != '0');

	 /* Get if project is unnaproved (row[4]) */
	 IsUnapproved = (row[4][0] != '0');

	 /* Get if project has been modified after review (row[5]) */
	 ModifiedAfterReview = (row[5][0] != '0');

	 /***** Check faults *****/
	 /* 1. Check title */
	 Faults->Title = HasTitle ? Err_SUCCESS :
				    Err_ERROR;

	 /* 2. Check description */
	 Faults->Description = HasDescription ? Err_SUCCESS :
					        Err_ERROR;

	 /* 3. Check number of students */
	 if (NumProposedStds == 0)
	    // The number of proposed students should be > 0
	    Faults->NumStds = Err_ERROR;
	 else
	   {
	    NumStdsRegisteredInPrj = Prj_DB_GetNumUsrsInPrj (PrjCod,Prj_ROLE_STD);
	    if (IsAssigned)		// Assigned
	       // In an assigned project the number of proposed students...
	       // ...should match the number of students registered in it
	       Faults->NumStds = NumProposedStds == NumStdsRegisteredInPrj ? Err_SUCCESS :
									     Err_ERROR;
	    else			// Not assigned
	       // A non assigned project should not have students registered in it
	       Faults->Assigned = NumStdsRegisteredInPrj == 0 ? Err_SUCCESS :
								Err_ERROR;
	   }

	 /* 4. Check review status */
	 Faults->ReviewStatus = IsUnapproved ? Err_ERROR :
					       Err_SUCCESS;
	 Faults->ModifTime    = ModifiedAfterReview? Err_ERROR :
						     Err_SUCCESS;
	}

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);
     }

   Faults->Prj = Faults->Title        == Err_ERROR ||
	         Faults->Description  == Err_ERROR ||
	         Faults->NumStds      == Err_ERROR ||
	         Faults->Assigned     == Err_ERROR ||
	         Faults->ReviewStatus == Err_ERROR ||
	         Faults->ModifTime    == Err_ERROR ? Err_ERROR :
						     Err_SUCCESS;
  }

/*****************************************************************************/
/************** Put an icon to warn about a fault in a project ***************/
/*****************************************************************************/

static void Prj_PutWarningIcon (void)
  {
   Ico_PutIcon ("warning64x64.gif",Ico_UNCHANGED,"","ICO16x16");
  }

/*****************************************************************************/
/********** Put an icon to toggle on/off some fields of a project ************/
/*****************************************************************************/

static void Prj_PutIconToTogglePrj (unsigned UniqueId,
                                    const char *Icon,const char *Text)
  {
   /***** Link to toggle on/off some fields of project *****/
   HTM_A_Begin ("href=\"\" title=\"%s\" class=\"FORM_IN_%s\""
                " onclick=\"toggleProject('%u');return false;\"",
               Text,The_GetSuffix (),UniqueId);
      Ico_PutIconTextLink (Icon,Text);
   HTM_A_End ();
  }

/*****************************************************************************/
/***************** Show one row of table with all projects *******************/
/*****************************************************************************/

static void Prj_ShowTableAllPrjsOneRow (struct Prj_Project *Prj)
  {
   extern const char *HidVis_DateBlueClass[HidVis_NUM_HIDDEN_VISIBLE];
   extern const char *HidVis_DataClass[HidVis_NUM_HIDDEN_VISIBLE];
   extern const char *Txt_PROJECT_STATUS[Prj_NUM_PROPOSAL_TYPES];
   unsigned NumRoleToShow;
   static unsigned UniqueId = 0;
   char *Id;

   /***** Get data of this project *****/
   Prj_GetPrjDataByCod (Prj);

   /***** Begin row *****/
   HTM_TR_Begin ("class=\"%s\"",The_GetColorRows ());

      /***** Start date/time *****/
      UniqueId++;
      if (asprintf (&Id,"prj_creat_%u",UniqueId) < 0)
	 Err_NotEnoughMemoryExit ();
      HTM_TD_Begin ("id=\"%s\" class=\"LT %s\"",
		    Id,HidVis_DateBlueClass[Prj->Hidden]);
	 Dat_WriteLocalDateHMSFromUTC (Id,Prj->CreatTime,
				       Gbl.Prefs.DateFormat,Dat_SEPARATOR_BREAK,
				       Dat_WRITE_TODAY |
				       Dat_WRITE_DATE_ON_SAME_DAY |
				       Dat_WRITE_HOUR |
				       Dat_WRITE_MINUTE |
				       Dat_WRITE_SECOND);
      HTM_TD_End ();
      free (Id);

      /***** End date/time *****/
      UniqueId++;
      if (asprintf (&Id,"prj_modif_%u",UniqueId) < 0)
	 Err_NotEnoughMemoryExit ();
      HTM_TD_Begin ("id=\"%s\" class=\"LT %s\"",
		    Id,HidVis_DateBlueClass[Prj->Hidden]);
	 Dat_WriteLocalDateHMSFromUTC (Id,Prj->ModifTime,
				       Gbl.Prefs.DateFormat,Dat_SEPARATOR_BREAK,
				       Dat_WRITE_TODAY |
				       Dat_WRITE_DATE_ON_SAME_DAY |
				       Dat_WRITE_HOUR |
				       Dat_WRITE_MINUTE |
				       Dat_WRITE_SECOND);
      HTM_TD_End ();
      free (Id);

      /***** Project title *****/
      HTM_TD_Begin ("class=\"LT %s_%s\"",
		    HidVis_DataClass[Prj->Hidden],The_GetSuffix ());
	 HTM_Txt (Prj->Title);
      HTM_TD_End ();

      /***** Department *****/
      Prj_ShowTableAllPrjsDpt (Prj);

      /***** Assigned? *****/
      HTM_TD_Begin ("class=\"LT %s_%s\"",
		    HidVis_DataClass[Prj->Hidden],The_GetSuffix ());
	 HTM_Txt (*Prj_Assigned[Prj->Assigned].Txt);
      HTM_TD_End ();

      /***** Number of students *****/
      HTM_TD_Begin ("class=\"LT %s_%s\"",
		    HidVis_DataClass[Prj->Hidden],The_GetSuffix ());
	 HTM_Unsigned (Prj->NumStds);
      HTM_TD_End ();

      /***** Project members *****/
      for (NumRoleToShow = 0;
	   NumRoleToShow < Prj_NUM_ROLES_TO_SHOW;
	   NumRoleToShow++)
	 Prj_ShowTableAllPrjsMembersWithARole (Prj,Prj_RolesToShow[NumRoleToShow]);

      /***** Proposal *****/
      HTM_TD_Begin ("class=\"LT %s_%s\"",
		    HidVis_DataClass[Prj->Hidden],The_GetSuffix ());
	 HTM_Txt (Txt_PROJECT_STATUS[Prj->Proposal]);
      HTM_TD_End ();

      /***** Write rows of data of this project *****/
      /* Description of the project */
      Prj_ShowTableAllPrjsTxtField (Prj,Prj->Description);

      /* Required knowledge to carry out the project */
      Prj_ShowTableAllPrjsTxtField (Prj,Prj->Knowledge);

      /* Required materials to carry out the project */
      Prj_ShowTableAllPrjsTxtField (Prj,Prj->Materials);

      /* Link to view more info about the project */
      Prj_ShowTableAllPrjsURL (Prj);

   /***** End row *****/
   HTM_TR_End ();
  }

/*****************************************************************************/
/****************** Show department associated to project ********************/
/*****************************************************************************/

static void Prj_ShowTableAllPrjsDpt (const struct Prj_Project *Prj)
  {
   extern const char *HidVis_DataClass[HidVis_NUM_HIDDEN_VISIBLE];
   struct Dpt_Department Dpt;

   /***** Get data of department *****/
   Dpt.DptCod = Prj->DptCod;
   Dpt_GetDptDataByCod (&Dpt);

   /***** Show department *****/
   HTM_TD_Begin ("class=\"LT %s_%s\"",
		 HidVis_DataClass[Prj->Hidden],The_GetSuffix ());
      HTM_Txt (Dpt.FullName);
   HTM_TD_End ();
  }

/*****************************************************************************/
/*********************** Show text field in a project ************************/
/*****************************************************************************/

static void Prj_ShowTableAllPrjsTxtField (struct Prj_Project *Prj,
                                          char *TxtField)
  {
   extern const char *HidVis_DataClass[HidVis_NUM_HIDDEN_VISIBLE];

   /***** Change format *****/
   Str_ChangeFormat (Str_FROM_HTML,Str_TO_RIGOROUS_HTML,
                     TxtField,Cns_MAX_BYTES_TEXT,Str_DONT_REMOVE_SPACES);

   /***** Write text *****/
   HTM_TD_Begin ("class=\"LT %s_%s\"",
		 HidVis_DataClass[Prj->Hidden],The_GetSuffix ());
      HTM_Txt (TxtField);
   HTM_TD_End ();
  }

/*****************************************************************************/
/********************** Show URL associated to project ***********************/
/*****************************************************************************/

static void Prj_ShowTableAllPrjsURL (const struct Prj_Project *Prj)
  {
   extern const char *HidVis_DataClass[HidVis_NUM_HIDDEN_VISIBLE];

   /***** Show URL *****/
   HTM_TD_Begin ("class=\"LT %s_%s\"",
		 HidVis_DataClass[Prj->Hidden],The_GetSuffix ());
      HTM_Txt (Prj->URL);
   HTM_TD_End ();
  }

/*****************************************************************************/
/***** Show table cell for members with a role in table with all projects ****/
/*****************************************************************************/

static void Prj_ShowTableAllPrjsMembersWithARole (const struct Prj_Project *Prj,
                                                  Prj_RoleInProject_t RoleInPrj)
  {
   extern const char *HidVis_DataClass[HidVis_NUM_HIDDEN_VISIBLE];
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   unsigned NumUsr;
   unsigned NumUsrs;

   /***** Get users in project from database *****/
   NumUsrs = Prj_DB_GetUsrsInPrj (&mysql_res,Prj->PrjCod,RoleInPrj);

   /***** Begin column with list of all members with this role *****/
   HTM_TD_Begin ("class=\"LT %s_%s\"",
		 HidVis_DataClass[Prj->Hidden],The_GetSuffix ());

      if (NumUsrs)
	{
	 /***** Write users *****/
	 HTM_UL_Begin ("class=\"PRJ_LST_USR\"");

	    for (NumUsr = 0;
		 NumUsr < NumUsrs;
		 NumUsr++)
	      {
	       /* Get user's code */
	       row = mysql_fetch_row (mysql_res);
	       Gbl.Usrs.Other.UsrDat.UsrCod = Str_ConvertStrCodToLongCod (row[0]);

	       /* Get user's data */
	       if (Usr_ChkUsrCodAndGetAllUsrDataFromUsrCod (&Gbl.Usrs.Other.UsrDat,
							    Usr_DONT_GET_PREFS,
							    Usr_DONT_GET_ROLE_IN_CRS) == Exi_EXISTS)
		 {
		  /* Write user's name in "Surname1 Surname2, FirstName" format */
		  HTM_LI_Begin (NULL);
		     HTM_Txt (Gbl.Usrs.Other.UsrDat.Surname1);
		     if (Gbl.Usrs.Other.UsrDat.Surname2[0])
		       {
			HTM_SP ();
			HTM_Txt (Gbl.Usrs.Other.UsrDat.Surname2);
		       }
		     HTM_Comma ();
		     HTM_SP ();
		     HTM_Txt (Gbl.Usrs.Other.UsrDat.FrstName);
		  HTM_LI_End ();
		 }
	      }

	 HTM_UL_End ();
	}

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);

   /***** End column with list of all members with this role *****/
   HTM_TD_End ();
  }

/*****************************************************************************/
/************************** Get my role in a project *************************/
/*****************************************************************************/

void Prj_FlushCacheMyRolesInPrj (void)
  {
   Gbl.Cache.MyRolesInProject.Status = Cac_INVALID;
  }

unsigned Prj_GetMyRolesInPrj (long PrjCod)
  {
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   unsigned NumRoles;
   unsigned NumRole;
   Prj_RoleInProject_t RoleInPrj;

   /***** 1. Fast check: trivial cases *****/
   if (Gbl.Usrs.Me.UsrDat.UsrCod <= 0 ||
       PrjCod <= 0)
      return 0;

   /***** 2. Fast check: Is my role in project already calculated *****/
   if (Gbl.Cache.MyRolesInProject.Status == Cac_VALID &&
       Gbl.Cache.MyRolesInProject.PrjCod == PrjCod)
      return Gbl.Cache.MyRolesInProject.RolesInProject;

   /***** 3. Slow check: Get my role in project from database.
			 The result of the query should have one row or none *****/
   Gbl.Cache.MyRolesInProject.PrjCod         = PrjCod;
   Gbl.Cache.MyRolesInProject.RolesInProject = 0;
   NumRoles = Prj_DB_GetMyRolesInPrj (&mysql_res,PrjCod);
   for (NumRole = 0;
	NumRole < NumRoles;
	NumRole++)
     {
      row = mysql_fetch_row (mysql_res);
      RoleInPrj = Prj_ConvertUnsignedStrToRoleInPrj (row[0]);
      if (RoleInPrj != Prj_ROLE_UNK)
	 Gbl.Cache.MyRolesInProject.RolesInProject |= (1 << RoleInPrj);
     }
   DB_FreeMySQLResult (&mysql_res);
   Gbl.Cache.MyRolesInProject.Status = Cac_VALID;

   return Gbl.Cache.MyRolesInProject.RolesInProject;
  }

/*****************************************************************************/
/********************** Get role from unsigned string ************************/
/*****************************************************************************/

static Prj_RoleInProject_t Prj_ConvertUnsignedStrToRoleInPrj (const char *UnsignedStr)
  {
   unsigned UnsignedNum;

   if (sscanf (UnsignedStr,"%u",&UnsignedNum) == 1)
      if (UnsignedNum < Prj_NUM_ROLES_IN_PROJECT)
         return (Prj_RoleInProject_t) UnsignedNum;

   return Prj_ROLE_UNK;
  }

/*****************************************************************************/
/******************* Request users to be added to project ********************/
/*****************************************************************************/

void Prj_ReqAddStds (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   Prj_FormToSelectStds (&Prjs);
  }

void Prj_ReqAddTuts (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   Prj_FormToSelectTuts (&Prjs);
  }

void Prj_ReqAddEvls (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   Prj_FormToSelectEvls (&Prjs);
  }

static void Prj_FormToSelectStds (void *Prjs)
  {
   if (Prjs)
      Prj_FormToSelectUsrs ((struct Prj_Projects *) Prjs,Prj_ROLE_STD);
  }

static void Prj_FormToSelectTuts (void *Prjs)
  {
   if (Prjs)
      Prj_FormToSelectUsrs ((struct Prj_Projects *) Prjs,Prj_ROLE_TUT);
  }

static void Prj_FormToSelectEvls (void *Prjs)
  {
   if (Prjs)
      Prj_FormToSelectUsrs ((struct Prj_Projects *) Prjs,Prj_ROLE_EVL);
  }

static void Prj_FormToSelectUsrs (struct Prj_Projects *Prjs,
                                  Prj_RoleInProject_t RoleInPrj)
  {
   extern const char *Hlp_ASSESSMENT_Projects_add_user;
   extern const char *Txt_Add_USERS;
   extern const char *Txt_PROJECT_ROLES_PLURAL_abc[Prj_NUM_ROLES_IN_PROJECT];
   static Act_Action_t ActionAddUsr[Prj_NUM_ROLES_IN_PROJECT] =
     {
      [Prj_ROLE_UNK] = ActUnk,		// Unknown
      [Prj_ROLE_STD] = ActAddStdPrj,	// Student
      [Prj_ROLE_TUT] = ActAddTutPrj,	// Tutor
      [Prj_ROLE_EVL] = ActAddEvlPrj,	// Evaluator
     };
   char *TxtButton;


   /***** Get parameters *****/
   Prj_GetPars (Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs->Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Put form to select users *****/
   if (asprintf (&TxtButton,Txt_Add_USERS,
	         Txt_PROJECT_ROLES_PLURAL_abc[RoleInPrj]) < 0)
      Err_NotEnoughMemoryExit ();

   /***** List users to select some of them *****/
   Usr_PutFormToSelectUsrsToGoToAct (&Prj_MembersToAdd,
				     ActionAddUsr[RoleInPrj],Prj_PutCurrentPars,Prjs,
				     TxtButton,NULL,NULL,
                                     Hlp_ASSESSMENT_Projects_add_user,
                                     Btn_CONTINUE,
				     Frm_DONT_PUT_FORM);	// Do not put form with date range
   free (TxtButton);

   /***** Put a form to create/edit project *****/
   Prj_ReqCreatOrEditPrj (Prjs,Lay_DONT_HIGHLIGHT);

   /***** Show projects again *****/
   Prj_ShowProjects (Prjs);
  }

/*****************************************************************************/
/******* Get and check list of selected users, and show users' works  ********/
/*****************************************************************************/

void Prj_GetSelectedUsrsAndAddStds (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   Usr_GetSelectedUsrsAndGoToAct (&Prj_MembersToAdd,
				  Prj_AddStds,&Prjs,		// when user(s) selected
                                  Prj_FormToSelectStds,&Prjs);	// when no user selected
  }

void Prj_GetSelectedUsrsAndAddTuts (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   Usr_GetSelectedUsrsAndGoToAct (&Prj_MembersToAdd,
				  Prj_AddTuts,&Prjs,		// when user(s) selected
                                  Prj_FormToSelectTuts,&Prjs);	// when no user selected
  }

void Prj_GetSelectedUsrsAndAddEvls (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   Usr_GetSelectedUsrsAndGoToAct (&Prj_MembersToAdd,
				  Prj_AddEvls,&Prjs,		// when user(s) selected
                                  Prj_FormToSelectEvls,&Prjs);	// when no user selected
  }

/*****************************************************************************/
/**************************** Add users to project ***************************/
/*****************************************************************************/

static void Prj_AddStds (void *Prjs)
  {
   if (Prjs)
      Prj_AddUsrsToPrj ((struct Prj_Projects *) Prjs,Prj_ROLE_STD);
  }

static void Prj_AddTuts (void *Prjs)
  {
   if (Prjs)
      Prj_AddUsrsToPrj ((struct Prj_Projects *) Prjs,Prj_ROLE_TUT);
  }

static void Prj_AddEvls (void *Prjs)
  {
   if (Prjs)
      Prj_AddUsrsToPrj ((struct Prj_Projects *) Prjs,Prj_ROLE_EVL);
  }

static void Prj_AddUsrsToPrj (struct Prj_Projects *Prjs,
			      Prj_RoleInProject_t RoleInPrj)
  {
   extern const char *Txt_THE_USER_X_has_been_enroled_as_a_Y_in_the_project;
   extern const char *Txt_PROJECT_ROLES_SINGUL_abc[Prj_NUM_ROLES_IN_PROJECT][Usr_NUM_SEXS];
   const char *Ptr;

   /***** Get parameters *****/
   Prj_GetPars (Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs->Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Add the selected users to project *****/
   for (Ptr = Prj_MembersToAdd.List[Rol_UNK];
        *Ptr;
       )
     {
      /* Get next user */
      Par_GetNextStrUntilSeparParMult (&Ptr,Gbl.Usrs.Other.UsrDat.EnUsrCod,
				       Cry_BYTES_ENCRYPTED_STR_SHA256_BASE64);
      Usr_GetUsrCodFromEncryptedUsrCod (&Gbl.Usrs.Other.UsrDat);

      /* Get user's data */
      if (Usr_ChkUsrCodAndGetAllUsrDataFromUsrCod (&Gbl.Usrs.Other.UsrDat,
                                                   Usr_DONT_GET_PREFS,
                                                   Usr_DONT_GET_ROLE_IN_CRS) == Exi_EXISTS)
        {
	 /* Add user to project */
	 Prj_DB_AddUsrToPrj (Prjs->Prj.PrjCod,RoleInPrj,
			     Gbl.Usrs.Other.UsrDat.UsrCod);

	 /* Flush cache */
	 if (Usr_ItsMe (Gbl.Usrs.Other.UsrDat.UsrCod) == Usr_ME)
	    Prj_FlushCacheMyRolesInPrj ();

	 /* Show success alert */
	 Ale_ShowAlert (Ale_SUCCESS,Txt_THE_USER_X_has_been_enroled_as_a_Y_in_the_project,
			Gbl.Usrs.Other.UsrDat.FullName,
			Txt_PROJECT_ROLES_SINGUL_abc[RoleInPrj][Gbl.Usrs.Other.UsrDat.Sex]);
        }
     }

   /***** Free memory used by lists of selected encrypted users' codes *****/
   Usr_FreeListsSelectedEncryptedUsrsCods (&Prj_MembersToAdd);

   /***** Put form to edit project again *****/
   Prj_ReqCreatOrEditPrj (Prjs,Lay_HIGHLIGHT);

   /***** Show projects again *****/
   Prj_ShowProjects (Prjs);
  }

/*****************************************************************************/
/************ Request confirmation to remove user from project ***************/
/*****************************************************************************/

void Prj_ReqRemStd (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   Prj_ReqRemUsrFromPrj (&Prjs,Prj_ROLE_STD);
  }

void Prj_ReqRemTut (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   Prj_ReqRemUsrFromPrj (&Prjs,Prj_ROLE_TUT);
  }

void Prj_ReqRemEvl (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   Prj_ReqRemUsrFromPrj (&Prjs,Prj_ROLE_EVL);
  }

static void Prj_ReqRemUsrFromPrj (struct Prj_Projects *Prjs,
                                  Prj_RoleInProject_t RoleInPrj)
  {
   extern const char *Txt_Do_you_really_want_to_be_removed_as_a_X_from_the_project_Y;
   extern const char *Txt_Do_you_really_want_to_remove_the_following_user_as_a_X_from_the_project_Y;
   extern const char *Txt_PROJECT_ROLES_SINGUL_abc[Prj_NUM_ROLES_IN_PROJECT][Usr_NUM_SEXS];
   static Act_Action_t ActionRemUsr[Prj_NUM_ROLES_IN_PROJECT] =
     {
      [Prj_ROLE_UNK] = ActUnk,		// Unknown
      [Prj_ROLE_STD] = ActRemStdPrj,	// Student
      [Prj_ROLE_TUT] = ActRemTutPrj,	// Tutor
      [Prj_ROLE_EVL] = ActRemEvlPrj,	// Evaluator
     };
   const char *Question[Usr_NUM_ME_OR_OTHER] =
     {
      [Usr_ME   ] = Txt_Do_you_really_want_to_be_removed_as_a_X_from_the_project_Y,
      [Usr_OTHER] = Txt_Do_you_really_want_to_remove_the_following_user_as_a_X_from_the_project_Y
     };

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs->Prj);

   /***** Get parameters *****/
   Prj_GetPars (Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs->Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Get data of the project from database *****/
   Prj_GetPrjDataByCod (&Prjs->Prj);

   /***** Get user to be removed *****/
   switch (Usr_GetParOtherUsrCodEncryptedAndGetUsrData ())
     {
      case Exi_EXISTS:
	 switch (Prj_CheckIfICanEditPrj (&Prjs->Prj))
	   {
	    case Usr_CAN:
	       /***** Show question and button to remove user as a role from project *****/
	       /* Begin alert */
	       Ale_ShowAlertAndButtonBegin (Ale_QUESTION,
					    Question[Usr_ItsMe (Gbl.Usrs.Other.UsrDat.UsrCod)],
					    Txt_PROJECT_ROLES_SINGUL_abc[RoleInPrj][Gbl.Usrs.Other.UsrDat.Sex],
					    Prjs->Prj.Title);

		  /* Show user's record */
		  Rec_ShowSharedRecordUnmodifiable (&Gbl.Usrs.Other.UsrDat);

		  /* Show form to request confirmation */
		  Frm_BeginForm (ActionRemUsr[RoleInPrj]);
		     Prj_PutCurrentPars (Prjs);
		     Btn_PutButton (Btn_REMOVE,NULL);
		  Frm_EndForm ();

	       /* End alert */
	       Ale_ShowAlertAndButtonEnd (ActUnk,NULL,NULL,NULL,NULL,Btn_NO_BUTTON);
	       break;
	    case Usr_CAN_NOT:
	    default:
	       Ale_ShowAlertUserNotFoundOrYouDoNotHavePermission ();
	       break;
	   }
	 break;
      case Exi_DOES_NOT_EXIST:
      default:
	 Ale_ShowAlertUserNotFoundOrYouDoNotHavePermission ();
	 break;
     }

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs->Prj);

   /***** Put form to edit project again *****/
   Prj_ReqCreatOrEditPrj (Prjs,Lay_HIGHLIGHT);

   /***** Show projects again *****/
   Prj_ShowProjects (Prjs);
  }

/*****************************************************************************/
/************************ Remove user from project ***************************/
/*****************************************************************************/

void Prj_RemStd (void)
  {
   Prj_RemUsrFromPrj (Prj_ROLE_STD);
  }

void Prj_RemTut (void)
  {
   Prj_RemUsrFromPrj (Prj_ROLE_TUT);
  }

void Prj_RemEvl (void)
  {
   Prj_RemUsrFromPrj (Prj_ROLE_EVL);
  }

static void Prj_RemUsrFromPrj (Prj_RoleInProject_t RoleInPrj)
  {
   extern const char *Txt_THE_USER_X_has_been_removed_as_a_Y_from_the_project_Z;
   extern const char *Txt_PROJECT_ROLES_SINGUL_abc[Prj_NUM_ROLES_IN_PROJECT][Usr_NUM_SEXS];
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs.Prj);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Get data of the project from database *****/
   Prj_GetPrjDataByCod (&Prjs.Prj);

   /***** Get user to be removed *****/
   switch (Usr_GetParOtherUsrCodEncryptedAndGetUsrData ())
     {
      case Exi_EXISTS:
	 switch (Prj_CheckIfICanEditPrj (&Prjs.Prj))
	   {
	    case Usr_CAN:
	       /***** Remove user from the table of project-users *****/
	       Prj_DB_RemoveUsrFromPrj (Prjs.Prj.PrjCod,
					RoleInPrj,Gbl.Usrs.Other.UsrDat.UsrCod);

	       /***** Flush cache *****/
	       if (Usr_ItsMe (Gbl.Usrs.Other.UsrDat.UsrCod) == Usr_ME)
		  Prj_FlushCacheMyRolesInPrj ();

	       /***** Show success alert *****/
	       Ale_ShowAlert (Ale_SUCCESS,
			      Txt_THE_USER_X_has_been_removed_as_a_Y_from_the_project_Z,
			      Gbl.Usrs.Other.UsrDat.FullName,
			      Txt_PROJECT_ROLES_SINGUL_abc[RoleInPrj][Gbl.Usrs.Other.UsrDat.Sex],
			      Prjs.Prj.Title);
	       break;
	    case Usr_CAN_NOT:
	    default:
	       Ale_ShowAlertUserNotFoundOrYouDoNotHavePermission ();
	       break;
	   }
	 break;
      case Exi_DOES_NOT_EXIST:
      default:
	 Ale_ShowAlertUserNotFoundOrYouDoNotHavePermission ();
	 break;
     }

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs.Prj);

   /***** Put form to edit project again *****/
   Prj_ReqCreatOrEditPrj (&Prjs,Lay_HIGHLIGHT);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/********* Get parameter with the type or order in list of projects **********/
/*****************************************************************************/

static Prj_Order_t Prj_GetParPrjOrder (void)
  {
   return (Prj_Order_t)
	  Par_GetParUnsignedLong ("Order",0,Prj_NUM_ORDERS - 1,
				  (unsigned long) Prj_ORDER_DEFAULT);
  }

/*****************************************************************************/
/****************** Put a link (form) to edit one project ********************/
/*****************************************************************************/

static void Prj_PutIconsToRemEditOnePrj (const struct Prj_Projects *Prjs,
                                         const char *Anchor)
  {
   static Act_Action_t ActionHideUnhide[HidVis_NUM_HIDDEN_VISIBLE] =
     {
      [HidVis_HIDDEN] = ActUnhPrj,	// Hidden ==> action to unhide
      [HidVis_VISIBL] = ActHidPrj,	// Visible ==> action to hide
     };

   if (Prj_CheckIfICanEditPrj (&Prjs->Prj) == Usr_CAN)
     {
      /***** Icon to remove project *****/
      Ico_PutContextualIconToRemove (ActReqRemPrj,NULL,
                                     Prj_PutCurrentPars,Prjs);

      /***** Icon to hide/unhide project *****/
      Ico_PutContextualIconToHideUnhide (ActionHideUnhide,Anchor,
					 Prj_PutCurrentPars,Prjs,
					 Prjs->Prj.Hidden);

      /***** Icon to edit project *****/
      Ico_PutContextualIconToEdit (ActEdiOnePrj,NULL,
				   Prj_PutCurrentPars,Prjs);
     }

   if (Prj_CheckIfICanViewPrjFiles (Prjs->Prj.PrjCod) == Usr_CAN)
      /***** Icon to admin project documents *****/
      Ico_PutContextualIconToViewFiles (ActSeeOnePrj,
                                        Prj_PutCurrentPars,Prjs);

   /***** Icon to print project *****/
   Ico_PutContextualIconToPrint (ActPrnOnePrj,Prj_PutCurrentPars,Prjs);

   /***** Locked/unlocked project edition *****/
   switch (PrjCfg_CheckIfICanConfig ())
     {
      case Usr_CAN:
	 /* Icon to lock/unlock project edition */
	 if (Prjs->NumIndex)	// Project in list of projects
	    HTM_DIV_Begin ("id=\"prj_lck_%ld\" class=\"PRJ_LOCK\"",Prjs->Prj.PrjCod);
	 else			// Selected project shown before list of projects
	    HTM_DIV_Begin ("id=\"prj_lck\" class=\"PRJ_LOCK\"");
	 Prj_FormLockUnlock (&Prjs->Prj);
	 HTM_DIV_End ();
	 break;
      case Usr_CAN_NOT:
      default:
	 /* Icon to inform about locked/unlocked project edition */
	 Prj_PutIconOffLockedUnlocked (&Prjs->Prj);
	 break;
     }

   /***** Link to get resource link *****/
   Ico_PutContextualIconToGetLink (ActReqLnkPrj,NULL,
				   Prj_PutCurrentPars,Prjs);
  }

/*****************************************************************************/
/************************ Can I edit a given project? ************************/
/*****************************************************************************/

static Usr_Can_t Prj_CheckIfICanEditPrj (const struct Prj_Project *Prj)
  {
   switch (Gbl.Usrs.Me.Role.Logged)
     {
      case Rol_NET:
	 if (Prj->Locked == Prj_LOCKED)				// Locked edition
	    return Usr_CAN_NOT;
	 return ((Prj_GetMyRolesInPrj (Prj->PrjCod) &
	          (1 << Prj_ROLE_TUT))) ? Usr_CAN :	// Am I a tutor?
	        			  Usr_CAN_NOT;
      case Rol_TCH:
      case Rol_SYS_ADM:
	 return Usr_CAN;
      default:
	 return Usr_CAN_NOT;
     }
  }

/*****************************************************************************/
/************************** List all the projects ****************************/
/*****************************************************************************/

static void Prj_GetListPrjs (struct Prj_Projects *Prjs)
  {
   MYSQL_RES *mysql_res = NULL;	// Initialized to avoid freeing when not assigned
   struct Usr_ListUsrCods ListCods =
     {
      .Lst = NULL,
      .NumUsrs = 0
     };
   char *UsrsSubQuery = NULL;
   unsigned NumPrjsFromDB;
   unsigned NumPrjsAfterFilter = 0;
   unsigned NumPrj;
   struct Prj_Faults Faults;
   long PrjCod;

   /***** Get list of projects from database *****/
   if (Prjs->LstReadStatus == Cac_VALID)
      Prj_FreeListPrjs (Prjs);

   if (Prjs->Filter.RolPrj &&	// Any selector is on
       Prjs->Filter.Assign &&	// Any selector is on
       Prjs->Filter.Hidden &&	// Any selector is on
       Prjs->Filter.Faulti &&	// Any selector is on
       Prjs->Filter.Review)		// Any selector is on
     {
      /****** Get users selected *****/
      if (Prjs->Filter.Who == Usr_WHO_SELECTED)
	{
	 /* Count number of valid users in list of encrypted user codes */
	 ListCods.NumUsrs = Usr_CountNumUsrsInListOfSelectedEncryptedUsrCods (&Gbl.Usrs.Selected);

	 if (ListCods.NumUsrs)
	   {
	    /* Get list of users selected to show their projects */
	    Usr_GetListSelectedUsrCods (&Gbl.Usrs.Selected,&ListCods);

	    /* Create subquery string */
	    Usr_CreateSubqueryUsrCods (&ListCods,&UsrsSubQuery);
	   }
	}

      /***** Query database *****/
      NumPrjsFromDB = Prj_DB_GetListProjects (&mysql_res,Prjs,UsrsSubQuery);

      /****** Free users selected *****/
      if (Prjs->Filter.Who == Usr_WHO_SELECTED)
	 if (ListCods.NumUsrs)
           {
	    /* Free memory for subquery string */
	    Usr_FreeSubqueryUsrCods (UsrsSubQuery);

	    /* Free list of user codes */
	    Usr_FreeListSelectedUsrCods (&ListCods);
	   }

      if (NumPrjsFromDB) // Projects found...
	{
	 /***** Create list of projects *****/
	 if ((Prjs->LstPrjCods = calloc ((size_t) NumPrjsFromDB,
	                                     sizeof (*Prjs->LstPrjCods))) == NULL)
	    Err_NotEnoughMemoryExit ();

	 /***** Get the projects codes *****/
	 for (NumPrj = 0;
	      NumPrj < NumPrjsFromDB;
	      NumPrj++)
	   {
	    /* Get next project code */
	    if ((PrjCod = DB_GetNextCode (mysql_res)) < 0)
               Err_WrongProjectExit ();

	    /* Filter projects depending on faultiness */
	    switch (Prjs->Filter.Faulti)
	      {
	       case (1 << Prj_FAULTY):		// Faulty projects
		  Prj_CheckIfPrjIsFaulty (PrjCod,&Faults);
		  if (Faults.Prj == Err_ERROR)
		     Prjs->LstPrjCods[NumPrjsAfterFilter++] = PrjCod;
		  break;
	       case (1 << Prj_FAULTLESS):	// Faultless projects
		  Prj_CheckIfPrjIsFaulty (PrjCod,&Faults);
		  if (Faults.Prj == Err_SUCCESS)
		     Prjs->LstPrjCods[NumPrjsAfterFilter++] = PrjCod;
		  break;
	       default:				// All projects
		  Prjs->LstPrjCods[NumPrjsAfterFilter++] = PrjCod;
		  break;
	      }
	   }
	}

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);
     }

   Prjs->Num = NumPrjsAfterFilter;
   Prjs->LstReadStatus = Cac_VALID;
  }

/*****************************************************************************/
/********************* Get project data using its code ***********************/
/*****************************************************************************/

void Prj_GetPrjDataByCod (struct Prj_Project *Prj)
  {
   extern const char *Prj_DB_Proposal[Prj_NUM_PROPOSAL_TYPES];
   extern const char *Prj_DB_ReviewStatus[Prj_NUM_REVIEW_STATUS];
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   Prj_Proposal_t Proposal;
   Prj_ReviewStatus_t ReviewStatus;

   if (Prj->PrjCod > 0)
     {
      /***** Clear all project data *****/
      Prj_ResetPrj (Prj);

      /***** Get data of project *****/
      if (Prj_DB_GetProjectDataByCod (&mysql_res,Prj->PrjCod) == Exi_EXISTS)	// Project found...
	{
	 /* Get row */
	 row = mysql_fetch_row (mysql_res);

	 /* Get code of the project (row[0]),
	        code of the course (row[1])
	    and code of the department (row[2]) */
	 Prj->PrjCod = Str_ConvertStrCodToLongCod (row[0]);
	 Prj->HieCod = Str_ConvertStrCodToLongCod (row[1]);
	 Prj->DptCod = Str_ConvertStrCodToLongCod (row[2]);

	 /* Get whether the project is locked or not (row[3]),
	        whether the project is hidden or not (row[4])
	    and whether the project is assigned or not (row[5]) */
	 Prj->Locked   = Prj_GetLockedFromYN (row[3][0]);
	 Prj->Hidden   = HidVis_GetHiddenFromYN (row[4][0]);
	 Prj->Assigned = Prj_GetAssignedFromYN (row[5][0]);

	 /* Get number of students (row[6]) */
	 Prj->NumStds = Str_ConvertStrToUnsigned (row[6]);

	 /* Get project status (row[7]) */
	 Prj->Proposal = Prj_PROPOSAL_DEFAULT;
	 for (Proposal  = (Prj_Proposal_t) 0;
	      Proposal <= (Prj_Proposal_t) (Prj_NUM_PROPOSAL_TYPES - 1);
	      Proposal++)
	    if (!strcmp (Prj_DB_Proposal[Proposal],row[7]))
	      {
	       Prj->Proposal = Proposal;
	       break;
	      }

	 /* Get creation date/time (row[8] holds the creation UTC time)
	    and modification date/time (row[9] holds the modification UTC time) */
	 Prj->CreatTime = Dat_GetUNIXTimeFromStr (row[8]);
	 Prj->ModifTime = Dat_GetUNIXTimeFromStr (row[9]);

	 /* Get title (row[10]), description (row[11]), required knowledge (row[12]),
	    required materials (row[13]) and URL (row[14]) of the project */
	 Str_Copy (Prj->Title      ,row[10],sizeof (Prj->Title) - 1);
	 Str_Copy (Prj->Description,row[11],Cns_MAX_BYTES_TEXT);
	 Str_Copy (Prj->Knowledge  ,row[12],Cns_MAX_BYTES_TEXT);
	 Str_Copy (Prj->Materials  ,row[13],Cns_MAX_BYTES_TEXT);
	 Str_Copy (Prj->URL        ,row[14],sizeof (Prj->URL  ) - 1);

	 /* Get review status (row[15]), review time (row[16])
	    and review text (row[17]) */
	 Prj->Review.Status = Prj_REVIEW_STATUS_DEFAULT;
	 for (ReviewStatus  = (Prj_ReviewStatus_t) 0;
	      ReviewStatus <= (Prj_ReviewStatus_t) (Prj_NUM_REVIEW_STATUS - 1);
	      ReviewStatus++)
	    if (!strcmp (Prj_DB_ReviewStatus[ReviewStatus],row[15]))
	      {
	       Prj->Review.Status = ReviewStatus;
	       break;
	      }
	 Prj->Review.Time = Dat_GetUNIXTimeFromStr (row[16]);
	 Str_Copy (Prj->Review.Txt,row[17],Cns_MAX_BYTES_TEXT);
	}

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);
     }
   else
     {
      /***** Clear all project data *****/
      Prj->PrjCod = -1L;
      Prj_ResetPrj (Prj);
     }
  }

/*****************************************************************************/
/****************** Get if locked from a 'Y'/'N' character *******************/
/*****************************************************************************/

static Prj_Locked_t Prj_GetLockedFromYN (char Ch)
  {
   return Ch == 'Y' ? Prj_LOCKED :
		      Prj_UNLOCKED;
  }

/*****************************************************************************/
/***************** Get if assigned from a 'Y'/'N' character ******************/
/*****************************************************************************/

static Prj_Assigned_t Prj_GetAssignedFromYN (char Ch)
  {
   return Ch == 'Y' ? Prj_ASSIGNED :
		      Prj_NONASSIG;
  }

/*****************************************************************************/
/************************** Clear all project data ***************************/
/*****************************************************************************/

static void Prj_ResetPrj (struct Prj_Project *Prj)
  {
   if (Prj->PrjCod <= 0)	// If > 0 ==> keep value
      Prj->PrjCod = -1L;
   Prj->HieCod    = -1L;
   Prj->Locked	  = Prj_UNLOCKED;
   Prj->Hidden    = Prj_NEW_PRJ_HIDDEN_VISIBL_DEFAULT;
   Prj->Assigned  = Prj_NEW_PRJ_ASSIGNED_DEFAULT;
   Prj->NumStds   = 1;
   Prj->Proposal  = Prj_PROPOSAL_DEFAULT;
   Prj->CreatTime =
   Prj->ModifTime = (time_t) 0;
   Prj->Title[0]  = '\0';
   Prj->DptCod    = -1L;	// Unknown department
   Prj->Description[0] = '\0';
   Prj->Knowledge[0]   = '\0';
   Prj->Materials[0]   = '\0';
   Prj->URL[0]         = '\0';

   Prj->Review.Status = Prj_REVIEW_STATUS_DEFAULT;
   Prj->Review.Time   = (time_t) 0;
   Prj->Review.Txt[0] = '\0';
  }

/*****************************************************************************/
/*************************** Free list of projects ***************************/
/*****************************************************************************/

void Prj_FreeListPrjs (struct Prj_Projects *Prjs)
  {
   if (Prjs->LstReadStatus == Cac_VALID &&
       Prjs->LstPrjCods)
     {
      /***** Free memory used by the list of projects *****/
      free (Prjs->LstPrjCods);
      Prjs->LstPrjCods    = NULL;
      Prjs->Num           = 0;
      Prjs->LstReadStatus = Cac_INVALID;
     }
  }

/*****************************************************************************/
/**************** Ask for confirmation of removing a project *****************/
/*****************************************************************************/

void Prj_ReqRemPrj (void)
  {
   extern const char *Txt_Do_you_really_want_to_remove_the_project_X;
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs.Prj);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Get data of the project from database *****/
   Prj_GetPrjDataByCod (&Prjs.Prj);
   Prjs.SelectedPrjCod = Prjs.Prj.PrjCod;

   /***** Check if I can edit this project *****/
   if (Prj_CheckIfICanEditPrj (&Prjs.Prj) == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Show question and button to remove the project *****/
   Ale_ShowAlertRemove (ActRemPrj,NULL,
			Prj_PutCurrentPars,&Prjs,
			Txt_Do_you_really_want_to_remove_the_project_X,
			Prjs.Prj.Title);

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs.Prj);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/***************************** Remove a project ******************************/
/*****************************************************************************/

void Prj_RemovePrj (void)
  {
   extern const char *Txt_Project_X_removed;
   struct Prj_Projects Prjs;
   char PathRelPrj[PATH_MAX + 1];

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs.Prj);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Get data of the project from database *****/
   Prj_GetPrjDataByCod (&Prjs.Prj);	// Inside this function, the course is checked to be the current one
   Prjs.SelectedPrjCod = Prjs.Prj.PrjCod;

   /***** Check if I can edit this project *****/
   if (Prj_CheckIfICanEditPrj (&Prjs.Prj) == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Remove users in project *****/
   Prj_DB_RemoveUsrsFromPrj (Prjs.Prj.PrjCod);

   /***** Flush cache *****/
   Prj_FlushCacheMyRolesInPrj ();

   /***** Remove project *****/
   Prj_DB_RemovePrj (Prjs.Prj.PrjCod);

   /***** Remove information related to files in project *****/
   Brw_DB_RemovePrjFiles (Prjs.Prj.PrjCod);

   /***** Remove directory of the project *****/
   Fil_BuildPath (PathRelPrj,"%s/%lu/%s/%02u/%lu",
		  Cfg_PATH_CRS_PRIVATE,
		  (unsigned long) Prjs.Prj.HieCod,
		  Cfg_FOLDER_PRJ,
		  (unsigned) ((unsigned long) Prjs.Prj.PrjCod % 100),
		  (unsigned long) Prjs.Prj.PrjCod);
   Fil_RemoveFolderAndItsContent (PathRelPrj);

   /***** Write message to show the change made *****/
   Ale_ShowAlert (Ale_SUCCESS,Txt_Project_X_removed,Prjs.Prj.Title);

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs.Prj);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/*************************** Hide/unhide a project ***************************/
/*****************************************************************************/

void Prj_HidePrj (void)
  {
   Prj_HideUnhidePrj (HidVis_HIDDEN);
  }

void Prj_UnhidePrj (void)
  {
   Prj_HideUnhidePrj (HidVis_VISIBL);
  }

static void Prj_HideUnhidePrj (HidVis_HiddenOrVisible_t HiddenOrVisible)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs.Prj);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Get data of the project from database *****/
   Prj_GetPrjDataByCod (&Prjs.Prj);
   Prjs.SelectedPrjCod = Prjs.Prj.PrjCod;

   /***** Check if I can edit this project *****/
   if (Prj_CheckIfICanEditPrj (&Prjs.Prj) == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Hide/unhide project *****/
   Prj_DB_HideOrUnhideProject (Prjs.Prj.PrjCod,HiddenOrVisible);

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs.Prj);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/********************* Put a form to create/edit project *********************/
/*****************************************************************************/

void Prj_ReqCreatePrj (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Check if I can create new projects *****/
   if (Prj_CheckIfICanCreatePrjs (&Prjs) == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = -1L;	// It's a new, non existing, project

   /***** Form to create project *****/
   Prj_ReqCreatOrEditPrj (&Prjs,Lay_HIGHLIGHT);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

void Prj_ReqEditPrj (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Form to edit project *****/
   Prj_ReqCreatOrEditPrj (&Prjs,Lay_HIGHLIGHT);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

static void Prj_ReqCreatOrEditPrj (struct Prj_Projects *Prjs,
				   Lay_Highlight_t Highlight)
  {
   OldNew_OldNew_t OldNewPrj = Prjs->Prj.PrjCod > 0 ? OldNew_OLD :
						      OldNew_NEW;

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs->Prj);

   /***** Get from the database the data of the project *****/
   switch (OldNewPrj)
     {
      case OldNew_OLD:
	 /* Get data of the project from database */
	 Prj_GetPrjDataByCod (&Prjs->Prj);
	 break;
      case OldNew_NEW:
      default:
	 /* Initialize to empty project */
	 Prj_ResetPrj (&Prjs->Prj);
	 Prjs->Prj.CreatTime =
	 Prjs->Prj.ModifTime = Dat_GetStartExecutionTimeUTC ();
	 Prjs->Prj.DptCod = Gbl.Usrs.Me.UsrDat.Tch.DptCod;	// Default: my department
	 break;
     }
   Prjs->SelectedPrjCod = Prjs->Prj.PrjCod;

   /***** Put form to edit project *****/
   Prj_PutFormPrj (Prjs,Highlight,OldNewPrj);

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs->Prj);
  }

static void Prj_PutFormPrj (struct Prj_Projects *Prjs,
			    Lay_Highlight_t Highlight,OldNew_OldNew_t OldNewPrj)
  {
   extern const char *Hlp_ASSESSMENT_Projects_edit_project;
   extern const char *Par_CodeStr[Par_NUM_PAR_COD];
   extern const char *Txt_Project;
   extern const char *Txt_Title;
   extern const char *Txt_Department;
   extern const char *Txt_Another_department;
   extern const char *Txt_Assigned_QUESTION;
   extern const char *Txt_Number_of_students;
   extern const char *Txt_Proposal;
   extern const char *Txt_PROJECT_STATUS[Prj_NUM_PROPOSAL_TYPES];
   extern const char *Txt_Description;
   extern const char *Txt_Required_knowledge;
   extern const char *Txt_Required_materials;
   extern const char *Txt_URL;
   extern const char *Txt_Members;
   static struct
     {
      Act_Action_t Action;
      Btn_Button_t Button;
     } Forms[OldNew_NUM_OLD_NEW] =
     {
      [OldNew_OLD] = {ActChgPrj,Btn_SAVE_CHANGES},
      [OldNew_NEW] = {ActNewPrj,Btn_CREATE      }
     };
   Prj_Assigned_t Assign;
   Prj_Proposal_t Proposal;
   unsigned ProposalUnsigned;
   unsigned NumRoleToShow;
   char *SelectClass;
   Act_Action_t NextAction = Forms[OldNewPrj].Action;

   /***** Begin project box *****/
   switch (Highlight)
     {
      case Lay_HIGHLIGHT:
	 Box_BoxShadowBegin (Prjs->Prj.Title[0] ? Prjs->Prj.Title :
						  Txt_Project,
			     NULL,NULL,Hlp_ASSESSMENT_Projects_edit_project,
			     Box_NOT_CLOSABLE);
	 break;
      case Lay_DONT_HIGHLIGHT:
      default:
	 Box_BoxBegin (Prjs->Prj.Title[0] ? Prjs->Prj.Title :
					    Txt_Project,
		       NULL,NULL,
		       Hlp_ASSESSMENT_Projects_edit_project,Box_NOT_CLOSABLE);
	 break;
     }

      /***** 1. Project members *****/
      if (OldNewPrj == OldNew_OLD)	// Existing project
	{
	 HTM_FIELDSET_Begin (NULL);
	    HTM_LEGEND (Txt_Members);
	    HTM_TABLE_BeginWidePadding (2);
	       Prjs->View = Prj_EDIT_ONE_PROJECT;
	       for (NumRoleToShow = 0;
		    NumRoleToShow < Prj_NUM_ROLES_TO_SHOW;
		    NumRoleToShow++)
		  Prj_ShowProjectMembersWithARole (Prjs,Prj_RolesToShow[NumRoleToShow]);
	    HTM_TABLE_End ();
	 HTM_FIELDSET_End ();
	}

      /***** 2. Project data *****/
      HTM_FIELDSET_Begin (NULL);
	 HTM_LEGEND (Act_GetActTxt (NextAction));

	 /* Begin data form */
	 Frm_BeginForm (NextAction);
	    Prj_PutCurrentPars (Prjs);

	    /* Begin table */
	    HTM_TABLE_BeginWidePadding (2);

	       /* Project title */
	       HTM_TR_Begin (NULL);

		  /* Label */
		  Frm_LabelColumn ("Frm_C1 RT","Title",Txt_Title);

		  /* Data */
		  HTM_TD_Begin ("class=\"Frm_C2 LT\"");
		     HTM_INPUT_TEXT ("Title",Prj_MAX_CHARS_TITLE,Prjs->Prj.Title,
				     HTM_REQUIRED,
				     "id=\"Title\""
				     " class=\"Frm_C2_INPUT INPUT_%s\"",
				     The_GetSuffix ());
		  HTM_TD_End ();

	       HTM_TR_End ();

	       /* Department */
	       HTM_TR_Begin (NULL);

		  /* Label */
		  Frm_LabelColumn ("Frm_C1 RT",Par_CodeStr[ParCod_Dpt],Txt_Department);

		  /* Data */
		  HTM_TD_Begin ("class=\"Frm_C2 LT\"");
		     if (asprintf (&SelectClass,"Frm_C2_INPUT INPUT_%s",
				   The_GetSuffix ()) < 0)
			Err_NotEnoughMemoryExit ();
		     Dpt_WriteSelectorDpt (Gbl.Hie.Node[Hie_INS].HieCod,	// Departments in current institution
						  Prjs->Prj.DptCod,			// Selected department
						  Par_CodeStr[ParCod_Dpt],		// Parameter name
						  SelectClass,				// Selector class
						  0,					// First option
						  Txt_Another_department,		// Text when no department selected
						  HTM_NO_ATTR);
		     free (SelectClass);
		  HTM_TD_End ();

	       HTM_TR_End ();

	       /* Assigned? */
	       HTM_TR_Begin (NULL);

		  /* Label */
		  Frm_LabelColumn ("Frm_C1 RT","",Txt_Assigned_QUESTION);

		  /* Data */
		  HTM_TD_Begin ("class=\"Frm_C2 LM\"");
		     HTM_SELECT_Begin (HTM_NO_ATTR,NULL,
				       "name=\"Assigned\""
				       " class=\"Frm_C2_INPUT INPUT_%s\"",
				       The_GetSuffix ());
			for (Assign  = (Prj_Assigned_t) 0;
			     Assign <= (Prj_Assigned_t) (Prj_NUM_ASSIGNED - 1);
			     Assign++)
			   HTM_OPTION (HTM_Type_STRING,Prj_Assigned[Assign].YN,
				       Assign == Prjs->Prj.Assigned ? HTM_SELECTED :
									  HTM_NO_ATTR,
				       "%s",*Prj_Assigned[Assign].Txt);
		     HTM_SELECT_End ();
		  HTM_TD_End ();

	       HTM_TR_End ();

	       /* Number of students */
	       HTM_TR_Begin (NULL);

		  /* Label */
		  Frm_LabelColumn ("Frm_C1 RT","",Txt_Number_of_students);

		  /* Data */
		  HTM_TD_Begin ("class=\"Frm_C2 LM\"");
		     HTM_INPUT_LONG ("NumStds",0L,(long) UINT_MAX,
				     (long) Prjs->Prj.NumStds,
				     HTM_REQUIRED,
				     "class=\"Frm_C2_INPUT INPUT_%s\"",
				     The_GetSuffix ());
		  HTM_TD_End ();

	       HTM_TR_End ();

	       /* Proposal */
	       HTM_TR_Begin (NULL);

		  /* Label */
		  Frm_LabelColumn ("Frm_C1 RT","",Txt_Proposal);

		  /* Data */
		  HTM_TD_Begin ("class=\"Frm_C2 LM\"");
		     HTM_SELECT_Begin (HTM_NO_ATTR,NULL,
				       "name=\"Proposal\""
				       " class=\"Frm_C2_INPUT INPUT_%s\"",
				       The_GetSuffix ());
			for (Proposal  = (Prj_Proposal_t) 0;
			     Proposal <= (Prj_Proposal_t) (Prj_NUM_PROPOSAL_TYPES - 1);
			     Proposal++)
			  {
			   ProposalUnsigned = (unsigned) Proposal;
			   HTM_OPTION (HTM_Type_UNSIGNED,&ProposalUnsigned,
				       Prjs->Prj.Proposal == Proposal ? HTM_SELECTED :
									    HTM_NO_ATTR,
				       "%s",Txt_PROJECT_STATUS[Proposal]);
			  }
		     HTM_SELECT_End ();
		  HTM_TD_End ();

	       HTM_TR_End ();

	       /* Description of the project */
	       Prj_EditOnePrjTxtArea ("Description",Txt_Description,
				      Prjs->Prj.Description,12,
				      HTM_REQUIRED);

	       /* Required knowledge to carry out the project */
	       Prj_EditOnePrjTxtArea ("Knowledge",Txt_Required_knowledge,
				      Prjs->Prj.Knowledge,4,
				      HTM_NO_ATTR);

	       /* Required materials to carry out the project */
	       Prj_EditOnePrjTxtArea ("Materials",Txt_Required_materials,
				      Prjs->Prj.Materials,4,
				      HTM_NO_ATTR);

	       /* URL for additional info */
	       HTM_TR_Begin (NULL);

		  /* Label */
		  Frm_LabelColumn ("Frm_C1 RT","WWW",Txt_URL);

		  /* Data */
		  HTM_TD_Begin ("class=\"Frm_C2 LT DAT_%s\"",The_GetSuffix ());
		     HTM_INPUT_URL ("URL",Prjs->Prj.URL,
				    HTM_NO_ATTR,
				    "class=\"Frm_C2_INPUT INPUT_%s\"",
				    The_GetSuffix ());
		  HTM_TD_End ();

	       HTM_TR_End ();

	    /* End table */
	    HTM_TABLE_End ();

	    /* Send button */
	    Btn_PutButton (Forms[OldNewPrj].Button,NULL);

	 /* End data form */
	 Frm_EndForm ();

      HTM_FIELDSET_End ();

   /***** End project box *****/
   Box_BoxEnd ();
  }

/*****************************************************************************/
/************************ Show text row about a project **********************/
/*****************************************************************************/

static void Prj_EditOnePrjTxtArea (const char *Id,
                                   const char *Label,char *TxtField,
                                   unsigned NumRows,
                                   HTM_Attributes_t Attributes)
  {
   /***** Description *****/
   HTM_TR_Begin (NULL);

      /* Label */
      Frm_LabelColumn ("Frm_C1 RT",Id,Label);

      /* Data */
      HTM_TD_Begin ("class=\"Frm_C2 LT\"");
	 HTM_TEXTAREA_Begin (Attributes,
			     "id=\"%s\" name=\"%s\" rows=\"%u\""
			     " class=\"Frm_C2_INPUT INPUT_%s\"",
			     Id,Id,NumRows,The_GetSuffix ());
	    HTM_Txt (TxtField);
	 HTM_TEXTAREA_End ();
      HTM_TD_End ();

   HTM_TR_End ();
  }

/*****************************************************************************/
/*** Allocate memory for those parameters of a project with a lot of text ****/
/*****************************************************************************/

void Prj_AllocMemPrj (struct Prj_Project *Prj)
  {
   if ((Prj->Description = malloc (Cns_MAX_BYTES_TEXT + 1)) == NULL)
      Err_NotEnoughMemoryExit ();

   if ((Prj->Knowledge   = malloc (Cns_MAX_BYTES_TEXT + 1)) == NULL)
      Err_NotEnoughMemoryExit ();

   if ((Prj->Materials   = malloc (Cns_MAX_BYTES_TEXT + 1)) == NULL)
      Err_NotEnoughMemoryExit ();

   if ((Prj->Review.Txt  = malloc (Cns_MAX_BYTES_TEXT + 1)) == NULL)
      Err_NotEnoughMemoryExit ();
  }

/*****************************************************************************/
/****** Free memory of those parameters of a project with a lot of text ******/
/*****************************************************************************/

void Prj_FreeMemPrj (struct Prj_Project *Prj)
  {
   if (Prj->Description)
     {
      free (Prj->Description);
      Prj->Description = NULL;
     }
   if (Prj->Knowledge)
     {
      free (Prj->Knowledge);
      Prj->Knowledge = NULL;
     }
   if (Prj->Materials)
     {
      free (Prj->Materials);
      Prj->Materials = NULL;
     }
   if (Prj->Review.Txt)
     {
      free (Prj->Review.Txt);
      Prj->Review.Txt = NULL;
     }
  }

/*****************************************************************************/
/******************** Receive form to create a new project *******************/
/*****************************************************************************/

void Prj_ReceivePrj (void)
  {
   struct Prj_Projects Prjs;
   OldNew_OldNew_t OldNewPrj;
   Usr_Can_t ICanEditProject;
   Err_SuccessOrError_t SuccessOrError = Err_SUCCESS;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs.Prj);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   OldNewPrj = (Prjs.Prj.PrjCod = ParCod_GetPar (ParCod_Prj)) > 0 ? OldNew_OLD :
								    OldNew_NEW;
   switch (OldNewPrj)
     {
      case OldNew_OLD:
	 /* Get data of the project from database */
	 Prj_GetPrjDataByCod (&Prjs.Prj);

	 ICanEditProject = Prj_CheckIfICanEditPrj (&Prjs.Prj);
	 break;
      case OldNew_NEW:
      default:
	 /* Reset project data */
	 Prj_ResetPrj (&Prjs.Prj);

	 ICanEditProject = Prj_CheckIfICanCreatePrjs (&Prjs);
	 break;
     }
   Prjs.SelectedPrjCod = Prjs.Prj.PrjCod;

   /* Check if I can create/edit project */
   if (ICanEditProject == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /* Get project title */
   Par_GetParText ("Title",Prjs.Prj.Title,Prj_MAX_BYTES_TITLE);

   /* Get department, whether the project is assigned, number of students and status */
   Prjs.Prj.DptCod	= ParCod_GetPar (ParCod_Dpt);
   Prjs.Prj.Assigned	= Par_GetParBool ("Assigned") ? Prj_ASSIGNED :
						        Prj_NONASSIG;
   Prjs.Prj.NumStds	= (unsigned)
			  Par_GetParUnsignedLong ("NumStds",0,UINT_MAX,1);
   Prjs.Prj.Proposal	= (Prj_Proposal_t)
			  Par_GetParUnsignedLong ("Proposal",
					          0,Prj_NUM_PROPOSAL_TYPES - 1,
					          (unsigned long) Prj_PROPOSAL_DEFAULT);

   /* Get project description, required knowledge and required materials */
   Par_GetParHTML ("Description",Prjs.Prj.Description,Cns_MAX_BYTES_TEXT);	// Store in HTML format (not rigorous)
   Par_GetParHTML ("Knowledge"  ,Prjs.Prj.Knowledge  ,Cns_MAX_BYTES_TEXT);	// Store in HTML format (not rigorous)
   Par_GetParHTML ("Materials"  ,Prjs.Prj.Materials  ,Cns_MAX_BYTES_TEXT);	// Store in HTML format (not rigorous)

   /* Get degree WWW */
   Par_GetParText ("URL",Prjs.Prj.URL,WWW_MAX_BYTES_WWW);

   /***** Check if title is correct *****/
   if (!Prjs.Prj.Title[0])	// If there is not a project title
     {
      SuccessOrError = Err_ERROR;
      Ale_CreateAlertYouMustSpecifyTheTitle ();
     }

   /***** Create a new project or update an existing one *****/
   switch (SuccessOrError)
     {
      case Err_SUCCESS:
	 switch (OldNewPrj)
	   {
	    case OldNew_OLD:
	       /* Update project */
	       Prj_UpdatePrj (&Prjs.Prj);
	       break;
	    case OldNew_NEW:
	    default:
	       /* Create project (add new project to database) */
	       Prj_CreatePrj (&Prjs.Prj);
	       break;
	   }
	 break;
      case Err_ERROR:
      default:
	 Prj_PutFormPrj (&Prjs,Lay_HIGHLIGHT,OldNewPrj);
	 break;
     }

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs.Prj);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/************************** Create a new project *****************************/
/*****************************************************************************/

static void Prj_CreatePrj (struct Prj_Project *Prj)
  {
   /***** Set dates to now *****/
   Prj->CreatTime =
   Prj->ModifTime = Dat_GetStartExecutionTimeUTC ();

   /***** Create a new project *****/
   Prj->PrjCod = Prj_DB_CreateProject (Prj);

   /***** Insert creator as first tutor *****/
   Prj_DB_AddUsrToPrj (Prj->PrjCod,Prj_ROLE_TUT,Gbl.Usrs.Me.UsrDat.UsrCod);

   /***** Flush cache *****/
   Prj_FlushCacheMyRolesInPrj ();
  }

/*****************************************************************************/
/*********************** Update an existing project **************************/
/*****************************************************************************/

static void Prj_UpdatePrj (struct Prj_Project *Prj)
  {
   /***** Adjust date of last edition to now *****/
   Prj->ModifTime = Dat_GetStartExecutionTimeUTC ();

   /***** Update the data of the project *****/
   Prj_DB_UpdateProject (Prj);
  }

/*****************************************************************************/
/****** Put icons to request locking/unlocking edition of all projects *******/
/*****************************************************************************/

static void Prj_PutIconsToLockUnlockAllPrjs (struct Prj_Projects *Prjs)
  {
   static Act_Action_t NextAction[CloOpe_NUM_CLOSED_OPEN] =
     {
      [CloOpe_CLOSED] = ActReqLckAllPrj,
      [CloOpe_OPEN  ] = ActReqUnlAllPrj,
     };
   CloOpe_ClosedOrOpen_t ClosedOrOpen;

   /***** Put icon to lock/unlock all projects *****/
   for (ClosedOrOpen  = CloOpe_CLOSED;
        ClosedOrOpen <= CloOpe_OPEN;
        ClosedOrOpen++)
      Ico_PutContextualIconClosedOpen (NextAction[ClosedOrOpen],NULL,
				       Prj_PutCurrentPars,Prjs,
				       ClosedOrOpen);
  }

/*****************************************************************************/
/********** Request locking/unlocking edition of selected projects ***********/
/*****************************************************************************/

void Prj_ReqLockSelectedPrjsEdition (void)
  {
   extern const char *Txt_Do_you_want_to_lock_the_editing_of_the_X_selected_projects;
   extern const char *Txt_No_projects;
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Check if I can configure projects *****/
   if (PrjCfg_CheckIfICanConfig () == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);

   /***** Show question and button to lock all selected projects *****/
   /* Get list of projects */
   Prj_GetListPrjs (&Prjs);

   /* Show question and button */
   if (Prjs.Num)
      Ale_ShowAlertAndButton (ActLckAllPrj,NULL,NULL,
			      Prj_PutCurrentPars,&Prjs,
			      Btn_LOCK_EDITING,
			      Ale_QUESTION,Txt_Do_you_want_to_lock_the_editing_of_the_X_selected_projects,
			      Prjs.Num);
   else	// No projects found
      Ale_ShowAlert (Ale_INFO,Txt_No_projects);

   /* Free list of projects */
   Prj_FreeListPrjs (&Prjs);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

void Prj_ReqUnloSelectedPrjsEdition (void)
  {
   extern const char *Txt_Do_you_want_to_unlock_the_editing_of_the_X_selected_projects;
   extern const char *Txt_No_projects;
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Check if I can configure projects *****/
   if (PrjCfg_CheckIfICanConfig () == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);

   /***** Show question and button to unlock all selected projects *****/
   /* Get list of projects */
   Prj_GetListPrjs (&Prjs);

   /* Show question and button */
   if (Prjs.Num)
      Ale_ShowAlertAndButton (ActUnlAllPrj,NULL,NULL,
			      Prj_PutCurrentPars,&Prjs,
			      Btn_UNLOCK_EDITING,
			      Ale_QUESTION,Txt_Do_you_want_to_unlock_the_editing_of_the_X_selected_projects,
			      Prjs.Num);
   else	// No projects found
      Ale_ShowAlert (Ale_INFO,Txt_No_projects);

   /* Free list of projects */
   Prj_FreeListPrjs (&Prjs);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/***************** Lock/unlock edition of selected projects ******************/
/*****************************************************************************/

void Prj_LockSelectedPrjsEdition (void)
  {
   extern const char *Txt_No_projects;
   struct Prj_Projects Prjs;
   unsigned NumPrj;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Check if I can configure projects *****/
   if (PrjCfg_CheckIfICanConfig () == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);

   /***** Lock all selected projects *****/
   /* Get list of projects */
   Prj_GetListPrjs (&Prjs);

   /* Lock projects */
   if (Prjs.Num)
      for (NumPrj = 0;
	   NumPrj < Prjs.Num;
	   NumPrj++)
	 Prj_DB_LockProjectEdition (Prjs.LstPrjCods[NumPrj]);
   else	// No projects found
      Ale_ShowAlert (Ale_INFO,Txt_No_projects);

   /* Free list of projects */
   Prj_FreeListPrjs (&Prjs);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

void Prj_UnloSelectedPrjsEdition (void)
  {
   extern const char *Txt_No_projects;
   struct Prj_Projects Prjs;
   unsigned NumPrj;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Check if I can configure projects *****/
   if (PrjCfg_CheckIfICanConfig () == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);

   /***** Unlock all selected projects *****/
   /* Get list of projects */
   Prj_GetListPrjs (&Prjs);

   /* Unlock projects */
   if (Prjs.Num)
      for (NumPrj = 0;
	   NumPrj < Prjs.Num;
	   NumPrj++)
	 Prj_DB_UnlockProjectEdition (Prjs.LstPrjCods[NumPrj]);
   else	// No projects found
      Ale_ShowAlert (Ale_INFO,Txt_No_projects);

   /* Free list of projects */
   Prj_FreeListPrjs (&Prjs);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/******************** Form to lock/unlock project edition ********************/
/*****************************************************************************/

static void Prj_FormLockUnlock (const struct Prj_Project *Prj)
  {
   char *OnSubmit;
   /*
   +---------------------+
   | div (parent of form)|
   | +-----------------+ |
   | |    this form    | |
   | | +-------------+ | |
   | | |     icon    | | |
   | | +-------------+ | |
   | +-----------------+ |
   +---------------------+
   */

   /***** Form and icon to lock/unlock project edition *****/
   /* Form with icon */
   if (asprintf (&OnSubmit,"updateDivLockUnlockProject(this,"
			   "'act=%ld&ses=%s&PrjCod=%ld');"
			   " return false;",	// return false is necessary to not submit form
		 Act_GetActCod (Prj_LockUnlock[Prj->Locked].Action),
		 Gbl.Session.Id,
		 Prj->PrjCod) < 0)
      Err_NotEnoughMemoryExit ();
   Frm_BeginFormOnSubmit (ActUnk,OnSubmit);
      Ico_PutIconLink (Prj_LockUnlock[Prj->Locked].Icon,
                       Prj_LockUnlock[Prj->Locked].Color,
                       Prj_LockUnlock[Prj->Locked].Action);
   Frm_EndForm ();

   /* Free allocated memory for subquery */
   free (OnSubmit);
  }

/*****************************************************************************/
/********* Put icon to inform about locked/unlocked project edition **********/
/*****************************************************************************/

static void Prj_PutIconOffLockedUnlocked (const struct Prj_Project *Prj)
  {
   extern const char *Txt_LOCKED_UNLOCKED[Prj_NUM_LOCKED];

   /***** Icon to inform about locked/unlocked project edition *****/
   Ico_PutIconOff (Prj_LockUnlock[Prj->Locked].Icon,
                   Prj_LockUnlock[Prj->Locked].Color,
                   Txt_LOCKED_UNLOCKED[Prj->Locked]);
  }

/*****************************************************************************/
/************************** Lock edition of a project ************************/
/*****************************************************************************/

void Prj_LockPrjEdition (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Check if I can configure projects *****/
   if (PrjCfg_CheckIfICanConfig () == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs.Prj);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Get data of the project from database *****/
   Prj_GetPrjDataByCod (&Prjs.Prj);
   Prjs.SelectedPrjCod = Prjs.Prj.PrjCod;

   /***** Lock project edition *****/
   Prj_DB_LockProjectEdition (Prjs.Prj.PrjCod);
   Prjs.Prj.Locked = Prj_LOCKED;

   /***** Show updated form and icon *****/
   Prj_FormLockUnlock (&Prjs.Prj);

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs.Prj);
  }

/*****************************************************************************/
/************************* Unlock edition of a project ***********************/
/*****************************************************************************/

void Prj_UnloPrjEdition (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Check if I can configure projects *****/
   if (PrjCfg_CheckIfICanConfig () == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs.Prj);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Get data of the project from database *****/
   Prj_GetPrjDataByCod (&Prjs.Prj);
   Prjs.SelectedPrjCod = Prjs.Prj.PrjCod;

   /***** Unlock project edition *****/
   Prj_DB_UnlockProjectEdition (Prjs.Prj.PrjCod);
   Prjs.Prj.Locked = Prj_UNLOCKED;

   /***** Show updated form and icon *****/
   Prj_FormLockUnlock (&Prjs.Prj);

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs.Prj);
  }

/*****************************************************************************/
/********************** Change review status of a project ********************/
/*****************************************************************************/

void Prj_ChangeReviewStatus (void)
  {
   struct Prj_Projects Prjs;

   /***** Reset projects *****/
   Prj_ResetPrjsAndReadConfig (&Prjs);

   /***** Check if I can review projects *****/
   if (Prj_CheckIfICanReviewProjects () == Usr_CAN_NOT)
      Err_NoPermissionExit ();

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prjs.Prj);

   /***** Get parameters *****/
   Prj_GetPars (&Prjs,Usr_USE_LIST_SELECTED_USERS);
   Prjs.Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);

   /***** Get data of the project from database *****/
   Prj_GetPrjDataByCod (&Prjs.Prj);
   Prjs.SelectedPrjCod = Prjs.Prj.PrjCod;

   /***** Update review *****/
   Prjs.Prj.Review.Status = Prj_GetParReviewStatus ();
   Par_GetParHTML ("ReviewTxt",Prjs.Prj.Review.Txt,Cns_MAX_BYTES_TEXT);	// Store in HTML format (not rigorous)
   Prj_DB_UpdateReview (&Prjs.Prj);

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prjs.Prj);

   /***** Show projects again *****/
   Prj_ShowProjects (&Prjs);
  }

/*****************************************************************************/
/********************** Get parameter with review status *********************/
/*****************************************************************************/

static Prj_ReviewStatus_t Prj_GetParReviewStatus (void)
  {
   return (Prj_ReviewStatus_t)
	  Par_GetParUnsignedLong ("ReviewStatus",0,Prj_NUM_REVIEW_STATUS - 1,
				  (unsigned long) Prj_REVIEW_STATUS_DEFAULT);
  }

/*****************************************************************************/
/************************ Show rubrics in a project **************************/
/*****************************************************************************/

static void Prj_ShowRubrics (struct Prj_Projects *Prjs)
  {
   extern const char *Txt_Assessment;
   PrjCfg_RubricType_t RubricType;

   /***** Begin fieldset *****/
   HTM_FIELDSET_Begin (NULL);
      HTM_LEGEND (Txt_Assessment);

      /***** Show rubrics ready to fill them *****/
      Prj_ListOrPrintStdsRubricsCrs (Prjs);

      /***** Begin table *****/
      HTM_TABLE_BeginWideMarginPadding (1);

	 /***** Show rubrics of each type ready to fill them *****/
	 for (RubricType  = (PrjCfg_RubricType_t) 1;
	      RubricType <= (PrjCfg_RubricType_t) (PrjCfg_NUM_RUBRIC_TYPES - 1);
	      RubricType++)
	    if (Prj_CheckIfICanViewRubric (Prjs->Prj.PrjCod,RubricType) == Usr_CAN)
	       Prj_ShowRubricsOfType (Prjs,RubricType);

      /***** End table *****/
      HTM_TABLE_End ();

   /***** End fieldset *****/
   HTM_FIELDSET_End ();
  }

/*****************************************************************************/
/************************** List rubrics in project **************************/
/*****************************************************************************/

static void Prj_ListOrPrintStdsRubricsCrs (struct Prj_Projects *Prjs)
  {
   struct Rub_Rubrics Rubrics;
   struct Rub_ListRubCods LstRubsSel;
   struct Usr_ListUsrCods ListCods;

   /***** Reset rubrics *****/
   Rub_ResetRubrics (&Rubrics);

   /***** Get list of rubrics *****/
   Rub_GetListRubrics (&Rubrics);

   /***** Get list of students selected to show their rubrics *****/
   Prj_GetListStdUsrCodsInPrj (Prjs,&ListCods);

      /***** Get list of my selected rubrics in this course *****/
      Rub_GetListMyRubCods (&Rubrics,&LstRubsSel);

      /***** Put selector of rubrics *****/
      Rub_PutSelectorMyRubrics (&Rubrics,&LstRubsSel,
				ActSeeLstUsrRubPrj,Prj_PutCurrentPars,Prjs);

      /***** Show table with rubrics for every student in list *****/
      Rub_ListUsrsRubricsTable (&Rubrics,&LstRubsSel,&ListCods,
				ActChgScoCriPrj,Prj_PutCurrentPars,Prjs);

      /***** Free list of my selected rubric codes in this course *****/
      Rub_FreeListMyRubCods (&LstRubsSel);

   /***** Free list of user codes *****/
   Usr_FreeListSelectedUsrCods (&ListCods);
  }

static void Prj_GetListStdUsrCodsInPrj (struct Prj_Projects *Prjs,
				        struct Usr_ListUsrCods *ListCods)
  {
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   unsigned NumUsr;

   /***** Get users in project from database *****/
   ListCods->NumUsrs = Prj_DB_GetUsrsInPrj (&mysql_res,Prjs->Prj.PrjCod,Prj_ROLE_STD);

   /***** Create list of user codes *****/
   if ((ListCods->Lst = calloc ((size_t) ListCods->NumUsrs,
				sizeof (*ListCods->Lst))) == NULL)
      Err_NotEnoughMemoryExit ();

   /***** Loop over the list getting users' codes *****/
   for (NumUsr = 0;
	NumUsr < ListCods->NumUsrs;
	NumUsr++)
     {
      /* Get user's code */
      row = mysql_fetch_row (mysql_res);
      ListCods->Lst[NumUsr] = Str_ConvertStrCodToLongCod (row[0]);
     }
  }

/*****************************************************************************/
/************************ Show one rubric in a project ***********************/
/*****************************************************************************/

static void Prj_ShowRubricsOfType (struct Prj_Projects *Prjs,
                                   PrjCfg_RubricType_t RubricType)
  {
   MYSQL_RES *mysql_res;
   unsigned NumRubrics;
   Usr_Can_t ICanFill = Prj_CheckIfICanFillRubric (Prjs->Prj.PrjCod,RubricType);

   /***** Get project rubrics for current course from database *****/
   NumRubrics = Prj_DB_GetRubricsOfType (&mysql_res,RubricType);

   /***** Show each rubric *****/
   Rub_ShowRubricsToFill (Rsc_PROJECT,Prjs->Prj.PrjCod,ICanFill,
                          ActChgScoPrj,Prj_PutCurrentPars,Prjs,
			  NumRubrics,mysql_res);

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/************************* Who can view/fill rubrics *************************/
/*****************************************************************************/

static Usr_Can_t Prj_CheckIfICanViewRubric (long PrjCod,PrjCfg_RubricType_t WhichRubric)
  {
   switch (Gbl.Usrs.Me.Role.Logged)
     {
      case Rol_STD:
      case Rol_NET:
	 switch (WhichRubric)
	   {
	    case PrjCfg_RUBRIC_TUT:
	    case PrjCfg_RUBRIC_EVL:
	       return (Prj_GetMyRolesInPrj (PrjCod) & (1 << Prj_ROLE_TUT |			// I am a tutor...
		                                           1 << Prj_ROLE_EVL)) ? Usr_CAN :	// ...or an evaluator
		                                        			 Usr_CAN_NOT;
	    case PrjCfg_RUBRIC_GBL:
	       return Prj_GetMyRolesInPrj (PrjCod) ? Usr_CAN :	// I am a member
							 Usr_CAN_NOT;
	    case PrjCfg_RUBRIC_ERR:
	    default:
	       return Usr_CAN_NOT;
	   }
         return Usr_CAN_NOT;
      case Rol_TCH:	// Editing teachers in a course can view all rubrics
      case Rol_SYS_ADM:
         return Usr_CAN;
      default:
         return Usr_CAN_NOT;
     }
  }

static Usr_Can_t Prj_CheckIfICanFillRubric (long PrjCod,PrjCfg_RubricType_t WhichRubric)
  {
   switch (Gbl.Usrs.Me.Role.Logged)
     {
      case Rol_STD:
      case Rol_NET:
	 switch (WhichRubric)
	   {
	    case PrjCfg_RUBRIC_TUT:
	       return (Prj_GetMyRolesInPrj (PrjCod) & (1 << Prj_ROLE_TUT)) ? Usr_CAN :	// I am a tutor
										 Usr_CAN_NOT;
	    case PrjCfg_RUBRIC_EVL:
	       return (Prj_GetMyRolesInPrj (PrjCod) & (1 << Prj_ROLE_EVL)) ? Usr_CAN :	// Am I an evaluator
										 Usr_CAN_NOT;
	    case PrjCfg_RUBRIC_ERR:
	    case PrjCfg_RUBRIC_GBL:
	    default:
	       return Usr_CAN_NOT;
	   }
         return Usr_CAN_NOT;
      case Rol_TCH:	// Editing teachers in a course can fill all rubrics
      case Rol_SYS_ADM:
	 return Usr_CAN;
      default:
	 return Usr_CAN_NOT;
     }
  }

/*****************************************************************************/
/************* Change the score of a criterion in a project ******************/
/*****************************************************************************/

void Prj_ChangeCriterionScore (void)
  {
   struct Prj_Project Prj;
   struct Brw_FileBrowser FileBrowser;
   long CriCod;
   double Score;
   long RubCod;
   PrjCfg_RubricType_t WhichRubric;

   /***** Allocate memory for the project *****/
   Prj_AllocMemPrj (&Prj);

   /***** Get parameters *****/
   Prj.PrjCod = ParCod_GetAndCheckPar (ParCod_Prj);
   CriCod = ParCod_GetAndCheckPar (ParCod_Cri);
   Score = RubCri_GetParScore ();

   /***** Get data of the project from database *****/
   Prj_GetPrjDataByCod (&Prj);

   /***** Get which rubric match this criterion *****/
   if ((RubCod = Rub_DB_GetRubCodFromCriCod (CriCod)) <= 0)
      Err_WrongRubricExit ();
   if ((WhichRubric = Prj_DB_GetWichRubricFromRubCod (RubCod)) == PrjCfg_RUBRIC_ERR)
      Err_WrongRubricExit ();

   /***** Update review *****/
   switch (Prj_CheckIfICanFillRubric (Prj.PrjCod,WhichRubric))
     {
      case Usr_CAN:
	 Rub_DB_UpdateScore (Rsc_PROJECT,Prj.PrjCod,-1L,CriCod,Score);
	 break;
      case Usr_CAN_NOT:
      default:
	 Err_NoPermission ();
	 break;
     }

   /***** Free memory of the project *****/
   Prj_FreeMemPrj (&Prj);

   /***** Show again project including file browser *****/
   Prj_ShowOnePrj (&FileBrowser);
  }

/*****************************************************************************/
/********************** Remove all projects in a course **********************/
/*****************************************************************************/

void Prj_RemoveCrsPrjs (long HieCod)
  {
   /***** Remove users in projects of the course *****/
   Prj_DB_RemoveUsrsFromCrsPrjs (HieCod);

   /***** Flush cache *****/
   Prj_FlushCacheMyRolesInPrj ();

   /***** Remove configuration of projects in the course *****/
   Prj_DB_RemoveConfigOfCrsPrjs (HieCod);

   /***** Remove associations of rubrics to projects in the course *****/
   Prj_DB_RemoveRubricsOfCrsPrjs (HieCod);

   /***** Remove projects *****/
   Prj_DB_RemoveCrsPrjs (HieCod);
  }

/*****************************************************************************/
/******************* Remove user from all his/her projects *******************/
/*****************************************************************************/

void Prj_RemoveUsrFromPrjs (long UsrCod)
  {
   /***** Remove user from projects *****/
   Prj_DB_RemoveUsrFromProjects (UsrCod);

   /***** Flush cache *****/
   if (Usr_ItsMe (UsrCod) == Usr_ME)
      Prj_FlushCacheMyRolesInPrj ();
  }

/*****************************************************************************/
/************************ Show figures about projects ************************/
/*****************************************************************************/

void Prj_GetAndShowPrjsStats (Hie_Level_t HieLvl)
  {
   extern const char *Hlp_ANALYTICS_Figures_projects;
   extern const char *Txt_FIGURE_TYPES[Fig_NUM_FIGURES];
   extern const char *Txt_Number_of_BR_projects;
   extern const char *Txt_Number_of_BR_courses_with_BR_projects;
   extern const char *Txt_Average_number_BR_of_projects_BR_per_course;
   unsigned NumProjects;
   unsigned NumCoursesWithProjects;

   /***** Get the number of projects from this location *****/
   if ((NumProjects = Prj_DB_GetNumProjects (HieLvl)))
      NumCoursesWithProjects = Prj_DB_GetNumCoursesWithProjects (HieLvl);
   else
      NumCoursesWithProjects = 0;

   /***** Begin box and table *****/
   Box_BoxTableBegin (Txt_FIGURE_TYPES[Fig_PROJECTS],NULL,NULL,
                      Hlp_ANALYTICS_Figures_projects,Box_NOT_CLOSABLE,2);

      /***** Write table heading *****/
      HTM_TR_Begin (NULL);
	 HTM_TH (Txt_Number_of_BR_projects                      ,HTM_HEAD_RIGHT);
	 HTM_TH (Txt_Number_of_BR_courses_with_BR_projects      ,HTM_HEAD_RIGHT);
	 HTM_TH (Txt_Average_number_BR_of_projects_BR_per_course,HTM_HEAD_RIGHT);
      HTM_TR_End ();

      /***** Write number of projects *****/
      HTM_TR_Begin (NULL);
	 HTM_TD_Unsigned (NumProjects);
	 HTM_TD_Unsigned (NumCoursesWithProjects);
	 HTM_TD_Ratio (NumProjects,NumCoursesWithProjects);
      HTM_TR_End ();

   /***** End table and box *****/
   Box_BoxTableEnd ();
  }
