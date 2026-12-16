// swad_setting.c: user's settings / preferences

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
/********************************** Headers **********************************/
/*****************************************************************************/

#include <stddef.h>		// For NULL
#include <string.h>

#include "swad_action_list.h"
#include "swad_box.h"
#include "swad_calendar.h"
#include "swad_config.h"
#include "swad_cookie.h"
#include "swad_database.h"
#include "swad_date.h"
#include "swad_error.h"
#include "swad_figure.h"
#include "swad_form.h"
#include "swad_global.h"
#include "swad_HTML.h"
#include "swad_language.h"
#include "swad_layout.h"
#include "swad_menu.h"
#include "swad_notification.h"
#include "swad_parameter.h"
#include "swad_photo.h"
#include "swad_privacy.h"
#include "swad_rubric.h"
#include "swad_rubric_database.h"
#include "swad_setting.h"
#include "swad_setting_database.h"

/*****************************************************************************/
/*************** External global variables from others modules ***************/
/*****************************************************************************/

extern struct Globals Gbl;

/*****************************************************************************/
/************************* Private global variables **************************/
/*****************************************************************************/

static Pho_DisplayPhotos_t Set_DisplayPhotos = Pho_PHOTOS_DEFAULT;

/*****************************************************************************/
/***************************** Private prototypes ****************************/
/*****************************************************************************/

static void Set_PutIconsToSelectSideCols (void);
static void Set_PutIconsSideColumns (__attribute__((unused)) const void *Args);

static void Set_GetAndUpdateUsrListType (void);
static void Set_GetUsrListTypeFromForm (void);
static void Set_GetMyUsrListTypeFromDB (void);

/*****************************************************************************/
/***************************** Edit settings ******************************/
/*****************************************************************************/

void Set_EditSettings (void)
  {
   extern const char *Hlp_PROFILE_Settings_internationalization;
   extern const char *Hlp_PROFILE_Settings_design;
   extern const char *Txt_Internationalization;
   extern const char *Txt_Design;

   /***** Internationalization: language, first day of week, date format *****/
   Box_BoxBegin (Txt_Internationalization,NULL,NULL,
                 Hlp_PROFILE_Settings_internationalization,Box_NOT_CLOSABLE);
       Lan_PutBoxToSelectLanguage ();		// 1. Language
       Cal_PutIconsToSelectFirstDayOfWeek ();	// 2. First day of week
       Dat_PutBoxToSelectDateFormat ();		// 3. Date format
   Box_BoxEnd ();

   /***** Design: icon set, menu, theme, side columns *****/
   Box_BoxBegin (Txt_Design,NULL,NULL,
                 Hlp_PROFILE_Settings_design,Box_NOT_CLOSABLE);
      Ico_PutIconsToSelectIconSet ();		// 4. Icon set
      Mnu_PutIconsToSelectMenu ();		// 5. Menu
      The_PutIconsToSelectTheme ();		// 6. Theme
      Set_PutIconsToSelectSideCols ();		// 7. Side columns
      PhoSha_PutIconsToSelectPhotoShape ();	// 8. User photos
   Box_BoxEnd ();

   if (Gbl.Usrs.Me.Logged)
     {
      /***** Form to set my settings on privacy *****/
      Pri_EditMyPrivacy ();

      /***** Form to set my settings on cookies *****/
      Coo_EditMyPrefsOnCookies ();

      /***** Automatic email to notify of new events *****/
      Ntf_PutFormChangeNotifSentByEMail ();
     }
  }

/*****************************************************************************/
/******************** Get settings changed from current IP *******************/
/*****************************************************************************/

void Set_GetSettingsFromIP (void)
  {
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   const char *IP = Par_GetIP ();

   if (IP[0])
     {
      /***** Get settings from database *****/
      if (Set_DB_GetSettingsFromIP (&mysql_res) == Exi_EXISTS)
	{
	 row = mysql_fetch_row (mysql_res);

	 /* Get first day of week (row[0]),
	        date format (row[1]),
	        theme (row[2]),
	        icon set (row[3]),
	        menu (row[4]),
	        if user wants to show side columns (row[5]),
	        user photo shape (row[6]) */
	 Gbl.Prefs.FirstDayOfWeek = Cal_GetFirstDayOfWeekFromStr (row[0]);
	 Gbl.Prefs.DateFormat     = Dat_GetDateFormatFromStr (row[1]);
	 Gbl.Prefs.Theme          = The_GetThemeFromStr (row[2]);
	 Gbl.Prefs.IconSet        = Ico_GetIconSetFromStr (row[3]);
	 Gbl.Prefs.Menu           = Mnu_GetMenuFromStr (row[4]);
	 Gbl.Prefs.SideCols       = Set_GetSideColsFromStr (row[5]);
	 Gbl.Prefs.PhotoShape     = PhoSha_GetShapeFromStr (row[6]);
	}

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);
     }
  }

/*****************************************************************************/
/************************ Set settings from current IP ***********************/
/*****************************************************************************/

void Set_SetSettingsFromIP (void)
  {
   /***** Update IP settings for current IP in database *****/
   Set_DB_UpdateMyIPSettingsForThisIP ();

   /***** If I am logged, update my IP settings in database for all my IP's *****/
   if (Gbl.Usrs.Me.Logged)
      Set_DB_UpdateMyIPSettingsForAllMyIPs ();
  }

/*****************************************************************************/
/************ Put icons to select the layout of the side columns *************/
/*****************************************************************************/

static void Set_PutIconsToSelectSideCols (void)
  {
   extern const char *Hlp_PROFILE_Settings_columns;
   extern const char *Txt_Columns;
   extern const char *Txt_LAYOUT_SIDE_COLUMNS[4];
   unsigned SideCols;
   char Icon[32 + 1];

   Box_BoxBegin (Txt_Columns,Set_PutIconsSideColumns,NULL,
                 Hlp_PROFILE_Settings_columns,Box_NOT_CLOSABLE);
      Set_BeginSettingsHead ();
	 Set_BeginOneSettingSelector ();
	    for (SideCols  = 0;
		 SideCols <= Lay_SHOW_BOTH_COLUMNS;
		 SideCols++)
	      {
	       Set_BeginPref (SideCols == Gbl.Prefs.SideCols);
		  Frm_BeginForm (ActChgSidCol);
		     Par_PutParUnsigned (NULL,"SideCols",SideCols);
		     snprintf (Icon,sizeof (Icon),"layout%u%u_32x20.gif",
			       SideCols >> 1,SideCols & 1);
		     Ico_PutSettingIconLink (Icon,Ico_UNCHANGED,Txt_LAYOUT_SIDE_COLUMNS[SideCols]);
		  Frm_EndForm ();
	       Set_EndPref ();
	      }
	 Set_EndOneSettingSelector ();
      Set_EndSettingsHead ();
   Box_BoxEnd ();
  }

/*****************************************************************************/
/************** Put contextual icons in side-columns setting *****************/
/*****************************************************************************/

static void Set_PutIconsSideColumns (__attribute__((unused)) const void *Args)
  {
   /***** Put icon to show a figure *****/
   Fig_PutIconToShowFigure (Fig_SIDE_COLUMNS);
  }

/*****************************************************************************/
/*********************** Change layout of side columns ***********************/
/*****************************************************************************/

void Set_ChangeSideCols (void)
  {
   /***** Get param side-columns *****/
   Gbl.Prefs.SideCols = Set_GetParSideCols ();

   /***** Store side colums in database *****/
   if (Gbl.Usrs.Me.Logged)
      Set_DB_UpdateMySettingsAboutSideCols ();

   /***** Set settings from current IP *****/
   Set_SetSettingsFromIP ();
  }

/*****************************************************************************/
/************** Get parameter used to show/hide side columns *****************/
/*****************************************************************************/

unsigned Set_GetParSideCols (void)
  {
   return (unsigned) Par_GetParUnsignedLong ("SideCols",0,Lay_SHOW_BOTH_COLUMNS,
                                             Cfg_DEFAULT_COLUMNS);
  }

/*****************************************************************************/
/*************************** Get menu from string ****************************/
/*****************************************************************************/

unsigned Set_GetSideColsFromStr (const char *Str)
  {
   unsigned UnsignedNum;

   if (sscanf (Str,"%u",&UnsignedNum) == 1)
      if (UnsignedNum <= Lay_SHOW_BOTH_COLUMNS)
         return UnsignedNum;

   return Cfg_DEFAULT_COLUMNS;
  }

/*****************************************************************************/
/****************** Get and update type of list,        **********************/
/****************** number of columns in class photo    **********************/
/****************** and preference about viewing photos **********************/
/*****************************************************************************/

void Set_GetAndUpdatePrefsAboutUsrList (Pho_DisplayPhotos_t *DisplayPhotos)
  {
   /***** Get and update type of list *****/
   Set_GetAndUpdateUsrListType ();

   /***** Get and update preference about viewing photos *****/
   *DisplayPhotos = Set_GetAndUpdatePrefAboutDisplayPhotos ();
  }

/*****************************************************************************/
/****************** Get from form the type of users' list ********************/
/*****************************************************************************/

static void Set_GetAndUpdateUsrListType (void)
  {
   /***** Get type of list used to select users from form *****/
   Set_GetUsrListTypeFromForm ();

   switch (Gbl.Usrs.Me.ShowUsrsType)
     {
      case Set_SHOW_USRS_AS_CLASS_PHOTO:
      case Set_SHOW_USRS_AS_LISTING:
	 /* Save in the database the type of list preferred by me */
	 Set_DB_UpdateMyUsrListType ();
	 break;
      case Set_SHOW_USRS_UNKNOWN:
      default:
	 /* If parameter can't be retrieved from form,
	    get my preference from database */
	 Set_GetMyUsrListTypeFromDB ();
	 break;
     }
  }

/*****************************************************************************/
/***************** Put hidden parameters with type of list, ******************/
/***************** number of columns in class photo         ******************/
/***************** and preference about viewing photos      ******************/
/*****************************************************************************/

void Set_PutParsPrefsAboutUsrList (void)
  {
   Set_PutParShowUsrsType (Gbl.Usrs.Me.ShowUsrsType);
   Set_PutParDisplayPhotos (Set_DisplayPhotos);
  }

/*****************************************************************************/
/************* Put a hidden parameter with the users' list type **************/
/*****************************************************************************/

void Set_PutParShowUsrsType (Set_ShowUsrsType_t ShowUsrsType)
  {
   Par_PutParUnsigned (NULL,"UsrListType",(unsigned) ShowUsrsType);
  }

/*****************************************************************************/
/****************** Get from form the type of users' list ********************/
/*****************************************************************************/

static void Set_GetUsrListTypeFromForm (void)
  {
   Gbl.Usrs.Me.ShowUsrsType = (Set_ShowUsrsType_t)
	                  Par_GetParUnsignedLong ("UsrListType",
                                                  0,Set_NUM_SHOW_USRS_TYPES - 1,
                                                  (unsigned long) Set_SHOW_USRS_UNKNOWN);
  }

/*****************************************************************************/
/************** Get my preference about type of users' list ******************/
/*****************************************************************************/

static void Set_GetMyUsrListTypeFromDB (void)
  {
   extern const char *Set_DB_StringsUsrListTypes[Set_NUM_SHOW_USRS_TYPES];
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   Set_ShowUsrsType_t ListType;

   /***** Get type of listing of users from database *****/
   switch (Set_DB_GetMyUsrListType (&mysql_res))
     {
      case Exi_EXISTS:
	 /* Get type of users' listing used to select some of them */
	 Gbl.Usrs.Me.ShowUsrsType = Set_SHOW_USRS_TYPE_DEFAULT;
	 row = mysql_fetch_row (mysql_res);
	 if (row[0])
	    for (ListType  = (Set_ShowUsrsType_t) 0;
		 ListType <= (Set_ShowUsrsType_t) (Set_NUM_SHOW_USRS_TYPES - 1);
		 ListType++)
	       if (!strcasecmp (row[0],Set_DB_StringsUsrListTypes[ListType]))
		 {
		  Gbl.Usrs.Me.ShowUsrsType = ListType;
		  break;
		 }
	 break;
      case Exi_DOES_NOT_EXIST:
      default:
	 /* If I am an administrator or superuser
	    and I don't belong to current course,
	    then the result will be the default */
	 Gbl.Usrs.Me.ShowUsrsType = Set_SHOW_USRS_TYPE_DEFAULT;
	 break;
     }

   /***** Free structure that stores the query result *****/
   DB_FreeMySQLResult (&mysql_res);
  }

/*****************************************************************************/
/************ Form for selecting whether or not to display photos ************/
/*****************************************************************************/

void Set_FormDisplayPhotos (Act_Action_t NextAction,
			    void (*FuncPars) (const void *Args),const void *Args,
			    Pho_DisplayPhotos_t DisplayPhotos,
			    const char *OnSubmit)
  {
   Set_BeginOneSettingSelector ();
      Set_BeginPref (DisplayPhotos == Pho_PHOTOS_DISPLAY);
	 Frm_BeginFormAnchor (NextAction,Usr_USER_LIST_SECTION_ID);
	    if (FuncPars)
	       FuncPars (Args);
	    Set_PutButtonDisplayPhotos (DisplayPhotos,NULL,OnSubmit);
	 Frm_EndForm ();
      Set_EndPref ();
   Set_EndOneSettingSelector ();
  }

/*****************************************************************************/
/*** Show form to choice whether to display weights in rubric-based grading **/
/*****************************************************************************/

void Set_FormDisplayRubLimits (Act_Action_t NextAction,
			       void (*FuncPars) (const void *Args),const void *Args,
			       Rub_Display_t DisplayMinCrit,
			       Rub_Display_t DisplayMaxCrit)
  {
   extern const char *Txt_Display_minimum_criterion_values;
   extern const char *Txt_Display_maximum_criterion_values;

   Set_BeginOneSettingSelector ();
      Set_BeginPref (DisplayMinCrit == Rub_DISPLAY);
	 Frm_BeginFormAnchor (NextAction,Usr_USER_LIST_SECTION_ID);
	    if (FuncPars)
	       FuncPars (Args);
	    Set_PutButtonDisplayRubSetting (Txt_Display_minimum_criterion_values,
					    "DisplayMinCrit",DisplayMinCrit,
					    "greater-than-equal.svg");
	 Frm_EndForm ();
      Set_EndPref ();
      Set_BeginPref (DisplayMaxCrit == Rub_DISPLAY);
	 Frm_BeginFormAnchor (NextAction,Usr_USER_LIST_SECTION_ID);
	    if (FuncPars)
	       FuncPars (Args);
	    Set_PutButtonDisplayRubSetting (Txt_Display_maximum_criterion_values,
					    "DisplayMaxCrit",DisplayMaxCrit,
					    "less-than-equal.svg");
	 Frm_EndForm ();
      Set_EndPref ();
   Set_EndOneSettingSelector ();
  }

/*****************************************************************************/
/*** Show form to choice whether to display weights in rubric-based grading **/
/*****************************************************************************/

void Set_FormDisplayRubWeights (Act_Action_t NextAction,
				void (*FuncPars) (const void *Args),const void *Args,
				Rub_Display_t DisplayWeights)
  {
   extern const char *Txt_Display_weights;

   Set_BeginOneSettingSelector ();
      Set_BeginPref (DisplayWeights == Rub_DISPLAY);
	 Frm_BeginFormAnchor (NextAction,Usr_USER_LIST_SECTION_ID);
	    if (FuncPars)
	       FuncPars (Args);
	    Set_PutButtonDisplayRubSetting (Txt_Display_weights,
					    "DisplayWeights",DisplayWeights,
					    "scale-balanced.svg");
	 Frm_EndForm ();
      Set_EndPref ();
   Set_EndOneSettingSelector ();
  }

/*****************************************************************************/
/*********** Show form to choice whether to display users' photos ************/
/*****************************************************************************/

void Set_PutButtonDisplayPhotos (Pho_DisplayPhotos_t DisplayPhotos,
			         const char *FormId,const char *OnSubmit)
  {
   extern const char *Txt_Display_photos;

   // Input image can not be used to pass a value to the form,
   // so use a button with an image inside
   if (OnSubmit)
      HTM_BUTTON_Submit_Begin (Txt_Display_photos,FormId,
			       "name=\"DisplayPhotos\" value=\"%u\""
			       " class=\"BT_LINK\" onsubmit=\"%s\"",
			       (unsigned) (DisplayPhotos ==
					   Pho_PHOTOS_DISPLAY ? Pho_PHOTOS_DONT_DISPLAY :
							        Pho_PHOTOS_DISPLAY),
			       OnSubmit);
   else
      HTM_BUTTON_Submit_Begin (Txt_Display_photos,FormId,
			       "name=\"DisplayPhotos\" value=\"%u\""
			       " class=\"BT_LINK\"",
			       (unsigned) (DisplayPhotos ==
					   Pho_PHOTOS_DISPLAY ? Pho_PHOTOS_DONT_DISPLAY :
							        Pho_PHOTOS_DISPLAY));

   HTM_IMG (Cfg_URL_ICON_PUBLIC,"image-portrait.svg",Txt_Display_photos,
	    "class=\"ICO_HIGHLIGHT ICOx20 ICO_%s_%s\"",
	    Ico_GetPreffix (Ico_BLACK),The_GetSuffix ());

   HTM_BUTTON_End ();
  }

/*****************************************************************************/
/*** Show form to choice whether to display weights in rubric-based grading **/
/*****************************************************************************/

void Set_PutButtonDisplayRubSetting (const char *Title,const char *Name,
				     Rub_Display_t Value,
				     const char *Icon)
  {
   // Input image can not be used to pass a value to the form,
   // so use a button with an image inside
   HTM_BUTTON_Submit_Begin (Title,NULL,
			    "name=\"%s\" value=\"%u\" class=\"BT_LINK\"",
			    Name,
			    (unsigned) (Value == Rub_DISPLAY ? Rub_DONT_DISPLAY :
							       Rub_DISPLAY));

      HTM_IMG (Cfg_URL_ICON_PUBLIC,Icon,Title,
	       "class=\"ICO_HIGHLIGHT ICOx20 ICO_%s_%s\"",
	       Ico_GetPreffix (Ico_BLACK),The_GetSuffix ());

   HTM_BUTTON_End ();
  }

/*****************************************************************************/
/********** Get and update preference about photos in users' list ************/
/*****************************************************************************/

Pho_DisplayPhotos_t Set_GetAndUpdatePrefAboutDisplayPhotos (void)
  {
   Pho_DisplayPhotos_t DisplayPhotos;

   /***** Get and update whether to display users' photos *****/
   DisplayPhotos = Set_GetParDisplayPhotos ();
   switch (DisplayPhotos)
     {
      case Pho_PHOTOS_DONT_DISPLAY:
      case Pho_PHOTOS_DISPLAY:
	 Set_DB_UpdateMyPrefAboutDisplayPhotos (DisplayPhotos);
	 break;
      case Pho_PHOTOS_UNKNOWN:
      default:
	 /* If parameter can't be retrieved from form,
	    get my preference from database */
	 DisplayPhotos = Set_GetMyPrefAboutDisplayPhotosFromDB ();
	 break;
     }

   return Set_DisplayPhotos = DisplayPhotos;
  }

/*****************************************************************************/
/** Get and update my pref. about displaying weights in rubric-based grading */
/*****************************************************************************/

Rub_Display_t Set_GetAndUpdatePrefAboutDisplaySettingInRubrics (const char *Field,
								const char *ParName)
  {
   Rub_Display_t Value;

   /***** Get and update whether to display weights in rubric-based grading *****/
   Value = Set_GetParDisplaySettingInRubrics (ParName);
   switch (Value)
     {
      case Rub_DONT_DISPLAY:
      case Rub_DISPLAY:
	 Set_DB_UpdateMyPrefAboutDisplaySettingInRubrics (Field,Value);
	 break;
      case Rub_UNKNOWN:
      default:
	 /* If parameter can't be retrieved from form,
	    get my preference from database */
	 Value = Set_GetMyPrefAboutDisplaySettingInRubricsFromDB (Field);
	 break;
     }

   return Value;
  }

/*****************************************************************************/
/** Put a hidden parameter with the preference about photos in users' list ***/
/*****************************************************************************/

void Set_PutParDisplayPhotos (Pho_DisplayPhotos_t DisplayPhotos)
  {
   if (DisplayPhotos != Pho_PHOTOS_UNKNOWN)
      Par_PutParUnsigned (NULL,"DisplayPhotos",(unsigned) DisplayPhotos);
  }

/*****************************************************************************/
/************** Get from form the preference about users' photos *************/
/*****************************************************************************/

Pho_DisplayPhotos_t Set_GetParDisplayPhotos (void)
  {
   return (unsigned) Par_GetParUnsignedLong ("DisplayPhotos",0,Pho_NUM_PHOTOS - 1,
                                             (unsigned long) Pho_PHOTOS_UNKNOWN);	// If parameter does not exists
  }

/*****************************************************************************/
/* Get from form the pref. about displaying something in rubric-based grading */
/*****************************************************************************/

Rub_Display_t Set_GetParDisplaySettingInRubrics (const char *ParName)
  {
   return (unsigned) Par_GetParUnsignedLong (ParName,0,Rub_NUM_DISPLAY - 1,
                                             (unsigned long) Rub_UNKNOWN);	// If parameter does not exists
  }

/*****************************************************************************/
/***** Get my preference about photos in users' list for current course ******/
/*****************************************************************************/

Pho_DisplayPhotos_t Set_GetMyPrefAboutDisplayPhotosFromDB (void)
  {
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   Pho_DisplayPhotos_t DisplayPhotos = Pho_PHOTOS_DEFAULT;

   /***** If no user logged or not course selected... *****/
   if (Gbl.Usrs.Me.Logged && Gbl.Hie.Node[Hie_CRS].HieCod)
     {
      /***** Get whether displaying photos from database *****/
      if (Set_DB_GetMyPrefAboutDisplayingPhotos (&mysql_res) == Exi_EXISTS)
        {
         row = mysql_fetch_row (mysql_res);
         DisplayPhotos = row[0][0] == 'Y' ? Pho_PHOTOS_DISPLAY :
					    Pho_PHOTOS_DONT_DISPLAY;
        }

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);
     }

   return DisplayPhotos;
  }

/*****************************************************************************/
/**** Get my preference about displaying weights in rubric-based grading *****/
/*****************************************************************************/

Rub_Display_t Set_GetMyPrefAboutDisplaySettingInRubricsFromDB (const char *Field)
  {
   MYSQL_RES *mysql_res;
   MYSQL_ROW row;
   Rub_Display_t Value = Rub_DISPLAY_DEFAULT;

   /***** If no user logged or not course selected... *****/
   if (Gbl.Usrs.Me.Logged && Gbl.Hie.Node[Hie_CRS].HieCod)
     {
      /***** Get whether displaying weights from database *****/
      if (Set_DB_GetMyPrefAboutDisplaySettingInRubrics (&mysql_res,Field) == Exi_EXISTS)
        {
         row = mysql_fetch_row (mysql_res);
         Value = row[0][0] == 'Y' ? Rub_DISPLAY :
				    Rub_DONT_DISPLAY;
        }

      /***** Free structure that stores the query result *****/
      DB_FreeMySQLResult (&mysql_res);
     }

   return Value;
  }

/*****************************************************************************/
/*********** Head to select one or several settings using icons **************/
/*****************************************************************************/
/*
                +-- Container for several pref. selectors ---+
                |  +One pref.selector+  +One pref.selector+  |
                |  | +-----+ +-----+ |  | +-----+ +-----+ |  |
                |  | |Icon | |Icon | |  | |Icon | |Icon | |  |
                |  | |opt.A| |opt.B| |  | |opt.A| |opt.B| |  |
                |  | +-----+ +-----+ |  | +-----+ +-----+ |  |
                |  +-----------------+  +-----------------+  |
                +--------------------------------------------+
*/
void Set_BeginSettingsHead (void)
  {
   HTM_DIV_Begin ("class=\"PREF_CONTS\"");
  }

void Set_EndSettingsHead (void)
  {
   HTM_DIV_End ();
  }

void Set_BeginOneSettingSelector (void)
  {
   HTM_DIV_Begin ("class=\"PREF_CONT\"");
  }

void Set_EndOneSettingSelector (void)
  {
   HTM_DIV_End ();
  }

void Set_BeginPref (bool Condition)
  {
   HTM_DIV_Begin ("class=\"%s\"",
                  Condition ? "PREF_ON" :
                	      "PREF_OFF");
  }

void Set_EndPref (void)
  {
   HTM_DIV_End ();
  }
