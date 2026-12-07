// GuIdentifier.cpp : приведение имён экранов/элементов к идентификаторам C (P2.10).

#include "stdafx.h"
#include "GuIdentifier.h"

// Латинская буква A-Z/a-z: только ASCII допустим в идентификаторах export.
static BOOL GuIsAsciiLetter(wchar_t ch)
{
	return (ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z');
}

// Цифра 0-9: допустима со второй позиции идентификатора.
static BOOL GuIsAsciiDigit(wchar_t ch)
{
	return ch >= L'0' && ch <= L'9';
}

// Транслитерация одной буквы кириллицы (строчной и прописной) в латиницу.
// Возвращает NULL, если символ не кириллический; для Ъ/Ь возвращает пустую
// строку — твёрдый/мягкий знак в латинском идентификаторе не нужен.
static LPCTSTR GuTransliterateCyrillic(wchar_t ch)
{
	// Регистр для имени C не важен, поэтому строчная и прописная дают одно и то же.
	switch (ch)
	{
	case L'а': case L'А': return _T("a");
	case L'б': case L'Б': return _T("b");
	case L'в': case L'В': return _T("v");
	case L'г': case L'Г': return _T("g");
	case L'д': case L'Д': return _T("d");
	case L'е': case L'Е': return _T("e");
	case L'ё': case L'Ё': return _T("e");
	case L'ж': case L'Ж': return _T("zh");
	case L'з': case L'З': return _T("z");
	case L'и': case L'И': return _T("i");
	case L'й': case L'Й': return _T("j");
	case L'к': case L'К': return _T("k");
	case L'л': case L'Л': return _T("l");
	case L'м': case L'М': return _T("m");
	case L'н': case L'Н': return _T("n");
	case L'о': case L'О': return _T("o");
	case L'п': case L'П': return _T("p");
	case L'р': case L'Р': return _T("r");
	case L'с': case L'С': return _T("s");
	case L'т': case L'Т': return _T("t");
	case L'у': case L'У': return _T("u");
	case L'ф': case L'Ф': return _T("f");
	case L'х': case L'Х': return _T("h");
	case L'ц': case L'Ц': return _T("c");
	case L'ч': case L'Ч': return _T("ch");
	case L'ш': case L'Ш': return _T("sh");
	case L'щ': case L'Щ': return _T("sch");
	case L'ъ': case L'Ъ': return _T("");
	case L'ы': case L'Ы': return _T("y");
	case L'ь': case L'Ь': return _T("");
	case L'э': case L'Э': return _T("e");
	case L'ю': case L'Ю': return _T("yu");
	case L'я': case L'Я': return _T("ya");
	// Прочие кириллические алфавиты — чтобы не превращать текст целиком в '_'.
	case L'і': case L'І': return _T("i");
	case L'ї': case L'Ї': return _T("i");
	case L'є': case L'Є': return _T("e");
	case L'ґ': case L'Ґ': return _T("g");
	case L'ў': case L'Ў': return _T("u");
	default:
		return NULL;
	}
}

// Ключевые слова C89/C99/C11 и C++: generated-код не соберётся, если имя
// экрана/элемента совпадёт с ключевым словом.
static LPCTSTR const kGuReservedWords[] = {
	// C
	_T("auto"), _T("break"), _T("case"), _T("char"), _T("const"),
	_T("continue"), _T("default"), _T("do"), _T("double"), _T("else"),
	_T("enum"), _T("extern"), _T("float"), _T("for"), _T("goto"),
	_T("if"), _T("inline"), _T("int"), _T("long"), _T("register"),
	_T("restrict"), _T("return"), _T("short"), _T("signed"), _T("sizeof"),
	_T("static"), _T("struct"), _T("switch"), _T("typedef"), _T("union"),
	_T("unsigned"), _T("void"), _T("volatile"), _T("while"),
	_T("_Bool"), _T("_Complex"), _T("_Imaginary"),
	_T("_Alignas"), _T("_Alignof"), _T("_Atomic"), _T("_Generic"),
	_T("_Noreturn"), _T("_Static_assert"), _T("_Thread_local"),
	// C++
	_T("asm"), _T("bool"), _T("catch"), _T("class"), _T("const_cast"),
	_T("delete"), _T("dynamic_cast"), _T("explicit"), _T("export"), _T("false"),
	_T("friend"), _T("mutable"), _T("namespace"), _T("new"), _T("operator"),
	_T("private"), _T("protected"), _T("public"), _T("reinterpret_cast"),
	_T("static_cast"), _T("template"), _T("this"), _T("throw"), _T("true"),
	_T("try"), _T("typeid"), _T("typename"), _T("using"), _T("virtual"),
	_T("wchar_t")
};

// TRUE — имя совпадает с ключевым словом C/C++ (точное сравнение: C регистрозависим).
static BOOL GuIsReservedWord(LPCTSTR name)
{
	const int count = (int)(sizeof(kGuReservedWords) / sizeof(kGuReservedWords[0]));
	for (int i = 0; i < count; ++i)
	{
		if (_tcscmp(name, kGuReservedWords[i]) == 0)
			return TRUE;
	}
	return FALSE;
}

// Привести произвольную строку к допустимому идентификатору C (см. GuIdentifier.h).
CString GuIdentifierSanitize(const CString& desired, LPCTSTR fallbackBase)
{
	CString src = desired;
	src.Trim();

	// 1) Транслитерация кириллицы; всё прочее вне ASCII-букв/цифр — разделитель '_'.
	CString raw;
	for (int i = 0; i < src.GetLength(); ++i)
	{
		const wchar_t ch = src[i];
		LPCTSTR translit = GuTransliterateCyrillic(ch);
		if (translit != NULL)
			raw += translit;
		else if (GuIsAsciiLetter(ch) || GuIsAsciiDigit(ch))
			raw += ch;
		else
			raw += _T('_');
	}

	// 2) Схлопнуть повторы '_', убрать '_' по краям: "Мой экран" → "Moj_ehkran".
	//    Ведущие '_' тоже убираем: так имя не попадает в зарезервированное C
	//    пространство идентификаторов, начинающихся с '_'.
	CString collapsed;
	for (int i = 0; i < raw.GetLength(); ++i)
	{
		const wchar_t ch = raw[i];
		if (ch == L'_')
		{
			// Первый символ и повтор подряд пропускаем — останется одиночный разделитель.
			if (collapsed.IsEmpty() || collapsed[collapsed.GetLength() - 1] == L'_')
				continue;
		}
		collapsed += ch;
	}
	while (!collapsed.IsEmpty() && collapsed[collapsed.GetLength() - 1] == L'_')
		collapsed.Delete(collapsed.GetLength() - 1);

	// 3) Пустой результат — имя по умолчанию; ведущая цифра получает префикс '_'.
	if (collapsed.IsEmpty())
	{
		collapsed = (fallbackBase != NULL && fallbackBase[0] != 0)
			? CString(fallbackBase) : CString(_T("id"));
	}
	else if (GuIsAsciiDigit(collapsed[0]))
		collapsed.Insert(0, _T("_"));

	// 4) Лимит длины: имя уходит в имя файла tgui_<screen>funcs.*.
	if (collapsed.GetLength() > kGuIdentifierMaxLength)
		collapsed = collapsed.Left(kGuIdentifierMaxLength);

	// 5) Ключевое слово C/C++ — добавляем '_' (int → int_), оставляя место в лимите.
	if (GuIsReservedWord(collapsed))
	{
		if (collapsed.GetLength() >= kGuIdentifierMaxLength)
			collapsed = collapsed.Left(kGuIdentifierMaxLength - 1);
		collapsed += _T('_');
	}
	return collapsed;
}

// Сделать идентификатор уникальным среди taken (см. GuIdentifier.h).
CString GuIdentifierMakeUnique(const CString& base, const std::vector<CString>& taken)
{
	// base уже очищен GuIdentifierSanitize; страховка — непустая база для суффиксов.
	CString baseName = base.IsEmpty() ? CString(_T("id")) : base;
	if (baseName.GetLength() > kGuIdentifierMaxLength)
		baseName = baseName.Left(kGuIdentifierMaxLength);
	CString candidate = baseName;

	// Перебор с суффиксом _1, _2, … (практический предел — как у имён элементов).
	for (int attempt = 0; attempt < 1000000; ++attempt)
	{
		BOOL used = FALSE;
		for (size_t i = 0; i < taken.size(); ++i)
		{
			if (taken[i] == candidate)
			{
				used = TRUE;
				break;
			}
		}
		if (!used)
			return candidate;

		// Суффикс уменьшает базу, чтобы итоговое имя осталось в пределах лимита.
		CString suffix;
		suffix.Format(_T("_%d"), attempt + 1);
		int keep = kGuIdentifierMaxLength - suffix.GetLength();
		if (keep < 1)
			keep = 1;
		candidate = baseName.Left(keep) + suffix;
	}
	return candidate;
}
