// GuPropertyUiStrings.h : идентификаторы и макросы подписей панели свойств.
//
// Подписи вынесены из GuPropertiesPane.cpp в отдельный модуль, чтобы вся
// пользовательская терминология лежала в одном месте (UTF-8 с BOM).

#pragma once

// Подписи property grid — литералы в GuPropertyUiStrings.cpp (UTF-8 BOM).

// Идентификатор подписи; значение совпадает с порядком в GuPropUiStr().
enum GuPropUiId
{
	GuPropUi_Element = 0,	// заголовок строки «Элемент»
	GuPropUi_PickHint,		// подсказка «выберите элемент»
	GuPropUi_Position,		// группа «Позиция»
	GuPropUi_Width,			// «Ширина»
	GuPropUi_Height,		// «Высота»
	GuPropUi_Text,			// «Значение» (UTF-8, addparameter)
	GuPropUi_TextDesc,		// описание свойства значения
	GuPropUi_TextPosition,	// группа «Текст»
	GuPropUi_TextFullElement,	// флаг «Весь элемент»
	GuPropUi_TextFullDesc,	// описание флага «Весь элемент»
	GuPropUi_Font,			// «Шрифт»
	GuPropUi_BgPaint,		// «Тип фона» (bgpaint)
	GuPropUi_AlignH,		// «Выравнивание (г)»
	GuPropUi_AlignV,		// «Выравнивание (в)»
	GuPropUi_TextColors,	// (не используется как группа; см. TextColor*)
	GuPropUi_TextColorEn,	// «Цвет Enabled»
	GuPropUi_TextColorPress,	// «Цвет Pressed»
	GuPropUi_TextColorDis,	// «Цвет Disabled»
	GuPropUi_TextColorAct,	// «Цвет Active»
	GuPropUi_BackColors,	// группа «Фон»
	GuPropUi_BackColorEn,	// «Цвет Enabled» (фон)
	GuPropUi_BackColorPress,
	GuPropUi_BackColorDis,
	GuPropUi_BackColorAct,
	GuPropUi_BorderGroup,	// группа «Граница»
	GuPropUi_CornerRadius,	// радиус скругления углов, px
	GuPropUi_BorderWidth,	// толщина границы внутрь, px
	GuPropUi_BmpGroup,		// (не используется как группа)
	GuPropUi_BmpImageEn,	// «Изображение Enabled»
	GuPropUi_BmpImagePress,
	GuPropUi_BmpImageDis,
	GuPropUi_BmpImageAct,
	GuPropUi_BmpFileFilter,	// фильтр диалога выбора BMP
	GuPropUi_DesignGroup,	// группа «Дизайн» (имя и состояние идут в export, фиксация — только редактор)
	GuPropUi_DesignPreviewState,	// «Состояние отображения»
	GuPropUi_DesignPreviewDesc,	// описание предпросмотра
	GuPropUi_DesignLocked,		// «Зафиксирован»
	GuPropUi_DesignLockedDesc,	// описание фиксации
	GuPropUi_DesignElementName,	// «Имя» элемента
	GuPropUi_DesignElementNameDesc,
	GuPropUi_ScreenGroup,		// группа свойств активного экрана
	GuPropUi_ScreenName,		// имя экрана
	GuPropUi_ScreenNameDesc,	// описание имени экрана
	GuPropUi_Id,				// «ID» (вычисляемый идентификатор экрана/элемента, только чтение)
	GuPropUi_IdDesc,			// описание вычисляемого идентификатора
	GuPropUi_ScreenTextColor,	// цвет текста экрана
	GuPropUi_ScreenBackColor,	// цвет фона экрана
	GuPropUi_ScreenBgImage,		// фоновое изображение экрана
	GuPropUi_PrevScreen,			// «Род. экран» (TG_SCREEN::prevscreen)
	GuPropUi_ScreenDesignGroup,		// группа «Дизайн» экрана (подложка)
	GuPropUi_ScreenUnderlay,		// файл подложки
	GuPropUi_ScreenUnderlayTransparency,
	GuPropUi_ScreenUnderlayDisable,
	GuPropUi_ScreenUnderlayFileFilter,
	GuPropUi_ConfigRoot,			// корень дерева «Настройки GUI»
	GuPropUi_ConfigScreenGroup,	// дефолты экрана (TG_CONFIG scr*)
	GuPropUi_ConfigButtonGroup,	// дефолты элементов (TG_CONFIG btn*)
	// В группе «Элементы (по умолчанию)» три набора цветов (текст, фон, рамка)
	// идут подряд, поэтому подпись собирается из предмета и состояния:
	// «Цвет текста Enabled», «Цвет фона Pressed», «Цвет рамки Active» и т.д.
	// Раньше все три набора назывались «Цвет Enabled/Pressed/…» и были неотличимы.
	GuPropUi_ConfigBtnTextColors,	// «Цвет текста» — предмет подписи
	GuPropUi_ConfigBtnBackColors,	// «Цвет фона» — предмет подписи
	GuPropUi_ConfigBtnBorderColors,	// «Цвет рамки» — предмет подписи
	GuPropUi_StateEn,				// «Enabled» — состояние в подписи
	GuPropUi_StatePress,			// «Pressed»
	GuPropUi_StateDis,				// «Disabled»
	GuPropUi_StateAct,				// «Active»
	GuPropUi_ConfigMsgBoxGroup,	// message box (TG_CONFIG mb_*)
	GuPropUi_ConfigMbTextFont,		// mb_text_font
	GuPropUi_ConfigMbTextColor,		// mb_text_color
	GuPropUi_ConfigMbBoxBackColor,	// mb_box_backcolor
	GuPropUi_ConfigMbCaptFont,		// mb_capt_font
	GuPropUi_ConfigMbCaptTextColor,	// mb_capt_textcolor
	GuPropUi_ConfigMbCaptBackColor,	// mb_capt_backcolor
	GuPropUi_FuncsGroup,			// группа «Функции»
	GuPropUi_FuncPaint,				// «Отрисовка» (_call_paint)
	GuPropUi_FuncProcess,			// «Работа» (_call_process)
	GuPropUi_FuncPress,				// «Нажатие» (_call_press)
	GuPropUi_FuncLongpress,			// «Удержание» (_call_longpress)
	GuPropUi_FuncCustomName,		// «Имя функции» (при «Своя»)
	GuPropUi_FuncCustomNameDesc,
	GuPropUi_FuncPaintDecor,		// «Своя (декор)»: функция отрисовки фона с примитивами
	GuPropUi_OtherGroup,			// группа «Другое» (childscreen и др.)
	GuPropUi_RepaintOnPress,		// «Перерисовывать при нажатии» (options.repaintonpress)
	GuPropUi_RepaintOnPressDesc,	// описание флага
	GuPropUi_ChildScreen,			// «Дочерний экран» (TG_BUTTON::childscreen)
	GuPropUi_ChildScreenNone,		// пункт «Нет» в списке экранов
	// Примитивы фона (plan.md §7.3): вид только для справки,
	// геометрия и стиль — свой набор строк на каждый вид.
	GuPropUi_PrimGroup,				// группа «Примитив»
	GuPropUi_PrimKind,				// «Вид» (только чтение)
	GuPropUi_PrimKindDesc,			// описание: вид не меняется
	GuPropUi_PrimGeometry,			// группа «Геометрия»
	GuPropUi_PrimStyle,				// группа «Стиль»
	GuPropUi_PrimFillOn,			// флаг «Заливка»
	GuPropUi_PrimBorderOn,			// флаг «Контур»
	GuPropUi_PrimFillColor,			// «Цвет заливки»
	GuPropUi_PrimBorderColor,		// «Цвет контура»
	GuPropUi_PrimBorderWidth,		// «Толщина контура» / линии
	GuPropUi_PrimRadius,			// радиус круга, px
	GuPropUi_PrimCenterX,			// «X центра»
	GuPropUi_PrimCenterY,			// «Y центра»
	GuPropUi_PrimPointX1,			// «X1» линии
	GuPropUi_PrimPointY1,			// «Y1» линии
	GuPropUi_PrimPointX2,			// «X2» линии
	GuPropUi_PrimPointY2,			// «Y2» линии
	GuPropUi_PrimLineColor,			// «Цвет» линии (у линии нет «контура»)
	GuPropUi_PrimLineWidth,			// «Толщина» линии
	GuPropUi_PrimTextColor,			// «Цвет текста» текстового примитива
	GuPropUi_PrimBackColor,			// «Цвет фона» региона текста
	GuPropUi_PrimImage,				// «Изображение» примитива-картинки
};

// Вернуть текст подписи; для неизвестного id — пустая строка.
LPCTSTR GuPropUiStr(GuPropUiId id);

#define GU_PROP_STR_ELEMENT         GuPropUiStr(GuPropUi_Element)
#define GU_PROP_STR_PICK_HINT       GuPropUiStr(GuPropUi_PickHint)
#define GU_PROP_STR_POSITION        GuPropUiStr(GuPropUi_Position)
#define GU_PROP_STR_WIDTH           GuPropUiStr(GuPropUi_Width)
#define GU_PROP_STR_HEIGHT          GuPropUiStr(GuPropUi_Height)
#define GU_PROP_STR_TEXT            GuPropUiStr(GuPropUi_Text)
#define GU_PROP_STR_TEXT_DESC       GuPropUiStr(GuPropUi_TextDesc)
#define GU_PROP_STR_TEXT_POSITION   GuPropUiStr(GuPropUi_TextPosition)
#define GU_PROP_STR_TEXT_FULL_ELEMENT GuPropUiStr(GuPropUi_TextFullElement)
#define GU_PROP_STR_TEXT_FULL_DESC  GuPropUiStr(GuPropUi_TextFullDesc)
#define GU_PROP_STR_FONT            GuPropUiStr(GuPropUi_Font)
#define GU_PROP_STR_BG_PAINT        GuPropUiStr(GuPropUi_BgPaint)
#define GU_PROP_STR_ALIGN_H         GuPropUiStr(GuPropUi_AlignH)
#define GU_PROP_STR_ALIGN_V         GuPropUiStr(GuPropUi_AlignV)
#define GU_PROP_STR_TEXT_COLORS     GuPropUiStr(GuPropUi_TextColors)
#define GU_PROP_STR_TEXT_COLOR_EN       GuPropUiStr(GuPropUi_TextColorEn)
#define GU_PROP_STR_TEXT_COLOR_PRESS    GuPropUiStr(GuPropUi_TextColorPress)
#define GU_PROP_STR_TEXT_COLOR_DIS      GuPropUiStr(GuPropUi_TextColorDis)
#define GU_PROP_STR_TEXT_COLOR_ACT      GuPropUiStr(GuPropUi_TextColorAct)
#define GU_PROP_STR_BACK_GROUP      GuPropUiStr(GuPropUi_BackColors)
#define GU_PROP_STR_BACK_COLORS     GU_PROP_STR_BACK_GROUP
#define GU_PROP_STR_BACK_COLOR_EN       GuPropUiStr(GuPropUi_BackColorEn)
#define GU_PROP_STR_BACK_COLOR_PRESS    GuPropUiStr(GuPropUi_BackColorPress)
#define GU_PROP_STR_BACK_COLOR_DIS      GuPropUiStr(GuPropUi_BackColorDis)
#define GU_PROP_STR_BACK_COLOR_ACT      GuPropUiStr(GuPropUi_BackColorAct)
#define GU_PROP_STR_BORDER_GROUP    GuPropUiStr(GuPropUi_BorderGroup)
#define GU_PROP_STR_CORNER_RADIUS   GuPropUiStr(GuPropUi_CornerRadius)
#define GU_PROP_STR_BORDER_WIDTH    GuPropUiStr(GuPropUi_BorderWidth)
#define GU_PROP_STR_BMP_GROUP       GuPropUiStr(GuPropUi_BmpGroup)
#define GU_PROP_STR_BMP_IMAGE_EN        GuPropUiStr(GuPropUi_BmpImageEn)
#define GU_PROP_STR_BMP_IMAGE_PRESS      GuPropUiStr(GuPropUi_BmpImagePress)
#define GU_PROP_STR_BMP_IMAGE_DIS        GuPropUiStr(GuPropUi_BmpImageDis)
#define GU_PROP_STR_BMP_IMAGE_ACT        GuPropUiStr(GuPropUi_BmpImageAct)
#define GU_PROP_STR_BMP_FILE_FILTER GuPropUiStr(GuPropUi_BmpFileFilter)
#define GU_PROP_STR_DESIGN_GROUP    GuPropUiStr(GuPropUi_DesignGroup)
#define GU_PROP_STR_DESIGN_PREVIEW_STATE GuPropUiStr(GuPropUi_DesignPreviewState)
#define GU_PROP_STR_DESIGN_PREVIEW_DESC GuPropUiStr(GuPropUi_DesignPreviewDesc)
#define GU_PROP_STR_DESIGN_LOCKED       GuPropUiStr(GuPropUi_DesignLocked)
#define GU_PROP_STR_DESIGN_LOCKED_DESC  GuPropUiStr(GuPropUi_DesignLockedDesc)
#define GU_PROP_STR_DESIGN_ELEMENT_NAME GuPropUiStr(GuPropUi_DesignElementName)
#define GU_PROP_STR_DESIGN_ELEMENT_NAME_DESC GuPropUiStr(GuPropUi_DesignElementNameDesc)
#define GU_PROP_STR_SCREEN_GROUP        GuPropUiStr(GuPropUi_ScreenGroup)
#define GU_PROP_STR_SCREEN_NAME         GuPropUiStr(GuPropUi_ScreenName)
#define GU_PROP_STR_SCREEN_NAME_DESC    GuPropUiStr(GuPropUi_ScreenNameDesc)
#define GU_PROP_STR_ID                  GuPropUiStr(GuPropUi_Id)
#define GU_PROP_STR_ID_DESC             GuPropUiStr(GuPropUi_IdDesc)
#define GU_PROP_STR_SCREEN_TEXT_COLOR   GuPropUiStr(GuPropUi_ScreenTextColor)
#define GU_PROP_STR_SCREEN_BACK_COLOR   GuPropUiStr(GuPropUi_ScreenBackColor)
#define GU_PROP_STR_SCREEN_BG_IMAGE     GuPropUiStr(GuPropUi_ScreenBgImage)
#define GU_PROP_STR_PREV_SCREEN         GuPropUiStr(GuPropUi_PrevScreen)
#define GU_PROP_STR_SCREEN_DESIGN_GROUP GuPropUiStr(GuPropUi_ScreenDesignGroup)
#define GU_PROP_STR_SCREEN_UNDERLAY     GuPropUiStr(GuPropUi_ScreenUnderlay)
#define GU_PROP_STR_SCREEN_UNDERLAY_TRANSPARENCY GuPropUiStr(GuPropUi_ScreenUnderlayTransparency)
#define GU_PROP_STR_SCREEN_UNDERLAY_DISABLE GuPropUiStr(GuPropUi_ScreenUnderlayDisable)
#define GU_PROP_STR_SCREEN_UNDERLAY_FILTER GuPropUiStr(GuPropUi_ScreenUnderlayFileFilter)
#define GU_PROP_STR_CONFIG_ROOT           GuPropUiStr(GuPropUi_ConfigRoot)
#define GU_PROP_STR_CONFIG_SCREEN_GROUP   GuPropUiStr(GuPropUi_ConfigScreenGroup)
#define GU_PROP_STR_CONFIG_BUTTON_GROUP   GuPropUiStr(GuPropUi_ConfigButtonGroup)
// Предметы и состояния для сборки подписей цветов «Настроек GUI»:
// MakeConfigColorLabel(GU_PROP_STR_CONFIG_BTN_BORDER_COLORS, GU_PROP_STR_STATE_PRESS)
// даёт «Цвет рамки Pressed».
#define GU_PROP_STR_CONFIG_BTN_TEXT_COLORS   GuPropUiStr(GuPropUi_ConfigBtnTextColors)
#define GU_PROP_STR_CONFIG_BTN_BACK_COLORS   GuPropUiStr(GuPropUi_ConfigBtnBackColors)
#define GU_PROP_STR_CONFIG_BTN_BORDER_COLORS GuPropUiStr(GuPropUi_ConfigBtnBorderColors)
#define GU_PROP_STR_STATE_EN      GuPropUiStr(GuPropUi_StateEn)
#define GU_PROP_STR_STATE_PRESS   GuPropUiStr(GuPropUi_StatePress)
#define GU_PROP_STR_STATE_DIS     GuPropUiStr(GuPropUi_StateDis)
#define GU_PROP_STR_STATE_ACT     GuPropUiStr(GuPropUi_StateAct)
#define GU_PROP_STR_CONFIG_MSGBOX_GROUP   GuPropUiStr(GuPropUi_ConfigMsgBoxGroup)
#define GU_PROP_STR_CONFIG_MB_TEXT_FONT   GuPropUiStr(GuPropUi_ConfigMbTextFont)
#define GU_PROP_STR_CONFIG_MB_TEXT_COLOR  GuPropUiStr(GuPropUi_ConfigMbTextColor)
#define GU_PROP_STR_CONFIG_MB_BOX_BACK    GuPropUiStr(GuPropUi_ConfigMbBoxBackColor)
#define GU_PROP_STR_CONFIG_MB_CAPT_FONT   GuPropUiStr(GuPropUi_ConfigMbCaptFont)
#define GU_PROP_STR_CONFIG_MB_CAPT_TEXT   GuPropUiStr(GuPropUi_ConfigMbCaptTextColor)
#define GU_PROP_STR_CONFIG_MB_CAPT_BACK   GuPropUiStr(GuPropUi_ConfigMbCaptBackColor)
#define GU_PROP_STR_FUNCS_GROUP           GuPropUiStr(GuPropUi_FuncsGroup)
#define GU_PROP_STR_FUNC_PAINT            GuPropUiStr(GuPropUi_FuncPaint)
#define GU_PROP_STR_FUNC_PROCESS          GuPropUiStr(GuPropUi_FuncProcess)
#define GU_PROP_STR_FUNC_PRESS            GuPropUiStr(GuPropUi_FuncPress)
#define GU_PROP_STR_FUNC_LONGPRESS        GuPropUiStr(GuPropUi_FuncLongpress)
#define GU_PROP_STR_FUNC_CUSTOM_NAME      GuPropUiStr(GuPropUi_FuncCustomName)
#define GU_PROP_STR_FUNC_CUSTOM_NAME_DESC GuPropUiStr(GuPropUi_FuncCustomNameDesc)
#define GU_PROP_STR_FUNC_PAINT_DECOR      GuPropUiStr(GuPropUi_FuncPaintDecor)
#define GU_PROP_STR_OTHER_GROUP           GuPropUiStr(GuPropUi_OtherGroup)
#define GU_PROP_STR_REPAINT_ON_PRESS       GuPropUiStr(GuPropUi_RepaintOnPress)
#define GU_PROP_STR_REPAINT_ON_PRESS_DESC  GuPropUiStr(GuPropUi_RepaintOnPressDesc)
#define GU_PROP_STR_CHILD_SCREEN          GuPropUiStr(GuPropUi_ChildScreen)
#define GU_PROP_STR_CHILD_SCREEN_NONE     GuPropUiStr(GuPropUi_ChildScreenNone)

// Примитивы фона (plan.md §7.3).
#define GU_PROP_STR_PRIM_GROUP          GuPropUiStr(GuPropUi_PrimGroup)
#define GU_PROP_STR_PRIM_KIND           GuPropUiStr(GuPropUi_PrimKind)
#define GU_PROP_STR_PRIM_KIND_DESC      GuPropUiStr(GuPropUi_PrimKindDesc)
#define GU_PROP_STR_PRIM_GEOMETRY       GuPropUiStr(GuPropUi_PrimGeometry)
#define GU_PROP_STR_PRIM_STYLE          GuPropUiStr(GuPropUi_PrimStyle)
#define GU_PROP_STR_PRIM_FILL_ON        GuPropUiStr(GuPropUi_PrimFillOn)
#define GU_PROP_STR_PRIM_BORDER_ON      GuPropUiStr(GuPropUi_PrimBorderOn)
#define GU_PROP_STR_PRIM_FILL_COLOR     GuPropUiStr(GuPropUi_PrimFillColor)
#define GU_PROP_STR_PRIM_BORDER_COLOR   GuPropUiStr(GuPropUi_PrimBorderColor)
#define GU_PROP_STR_PRIM_BORDER_WIDTH   GuPropUiStr(GuPropUi_PrimBorderWidth)
#define GU_PROP_STR_PRIM_RADIUS         GuPropUiStr(GuPropUi_PrimRadius)
#define GU_PROP_STR_PRIM_CENTER_X       GuPropUiStr(GuPropUi_PrimCenterX)
#define GU_PROP_STR_PRIM_CENTER_Y       GuPropUiStr(GuPropUi_PrimCenterY)
#define GU_PROP_STR_PRIM_POINT_X1       GuPropUiStr(GuPropUi_PrimPointX1)
#define GU_PROP_STR_PRIM_POINT_Y1       GuPropUiStr(GuPropUi_PrimPointY1)
#define GU_PROP_STR_PRIM_POINT_X2       GuPropUiStr(GuPropUi_PrimPointX2)
#define GU_PROP_STR_PRIM_POINT_Y2       GuPropUiStr(GuPropUi_PrimPointY2)
// У линии нет заливки и «контура»: одна линия, поэтому подписи без слова «контур».
#define GU_PROP_STR_PRIM_LINE_COLOR     GuPropUiStr(GuPropUi_PrimLineColor)
#define GU_PROP_STR_PRIM_LINE_WIDTH     GuPropUiStr(GuPropUi_PrimLineWidth)
// У текста две предметные подписи: цвет самой надписи и цвет залитого региона.
#define GU_PROP_STR_PRIM_TEXT_COLOR     GuPropUiStr(GuPropUi_PrimTextColor)
#define GU_PROP_STR_PRIM_BACK_COLOR     GuPropUiStr(GuPropUi_PrimBackColor)
// Изображение примитива фона: выбор из таблицы IMAGE проекта.
#define GU_PROP_STR_PRIM_IMAGE          GuPropUiStr(GuPropUi_PrimImage)
