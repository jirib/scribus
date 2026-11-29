/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus
1.3.2 and which is in place.
*/
/***************************************************************************
							 -------------------
	begin                : Sun Nov 29 2026
	copyright            : (C) 2026 by Jiří Bělka
	email                : jirib79@gmail.com
 ***************************************************************************/
#ifndef DOCXSTYLEUTILS_H
#define DOCXSTYLEUTILS_H

#include <algorithm>
#include <QDomDocument>
#include <QDomElement>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>

/**
 * Helper utilities for DOCX style parsing, name formatting, dependency ordering
 * and filtering unused styles.
 */

struct DocxStyleEntry
{
	QString styleId;
	QString rawName;
	QString basedOn;
	bool isDefault { false };
	QDomElement element;
};

struct DocxUsedStyleIds
{
	QSet<QString> paragraph;
	QSet<QString> character;
};

/**
 * Merge style IDs found in one document part into an accumulated result.
 */
inline void docxMergeUsedStyleIds(DocxUsedStyleIds& target, const DocxUsedStyleIds& other)
{
	target.paragraph.unite(other.paragraph);
	target.character.unite(other.character);
}

/**
 * Return character style IDs referenced from a style definition via w:rStyle.
 * Paragraph styles can reference a linked/running character style this way;
 * such styles must be retained even when no run in the document uses them.
 */
inline QSet<QString> docxReferencedCharStyleIds(const QDomElement& styleElement)
{
	QSet<QString> ids;
	if (styleElement.isNull())
		return ids;

	const QDomNodeList rStyles = styleElement.elementsByTagName("w:rStyle");
	for (int i = 0; i < rStyles.size(); ++i)
	{
		const QString id = rStyles.at(i).toElement().attribute("w:val");
		if (!id.isEmpty())
			ids.insert(id);
	}
	return ids;
}

/**
 * OOXML booleans may be written as 1/true/on or 0/false/off.
 */
inline bool docxIsTrue(const QString& value)
{
	return value == "1"
	       || value.compare("true", Qt::CaseInsensitive) == 0
	       || value.compare("on", Qt::CaseInsensitive) == 0;
}

inline bool docxIsDefaultStyle(const QDomElement& style)
{
	return !style.isNull()
	       && style.hasAttribute("w:default")
	       && docxIsTrue(style.attribute("w:default"));
}

/**
 * Format the imported Scribus style name.
 * If prefix is enabled and itemName is non-empty, prepends "<itemName>_".
 * Falls back to styleId if rawName is empty.
 */
inline QString docxImportedStyleName(const QString& styleId, const QString& rawName, bool prefix, const QString& itemName)
{
	QString base = rawName.isEmpty() ? styleId : rawName;
	if (prefix && !itemName.isEmpty())
		return itemName + "_" + base;
	return base;
}

/**
 * Determine if a style should be treated as a root style.
 * A style is root if it does not specify basedOn or its basedOn target does not exist.
 */
inline bool docxIsRootStyle(const QString& basedOnId, const QHash<QString, QString>& idToNameMap)
{
	return basedOnId.isEmpty() || !idToNameMap.contains(basedOnId);
}

/**
 * Return the requested style IDs plus all of their basedOn ancestors.
 * Cycles are handled by the visited set.
 */
inline QSet<QString> docxStyleClosure(const QHash<QString, QString>& parentMap, const QSet<QString>& usedIds)
{
	QSet<QString> needed = usedIds;
	for (const QString& usedId : usedIds)
	{
		QSet<QString> visited;
		QString currentId = usedId;
		while (!currentId.isEmpty() && !visited.contains(currentId) && parentMap.contains(currentId))
		{
			needed.insert(currentId);
			visited.insert(currentId);
			currentId = parentMap.value(currentId);
		}
	}
	return needed;
}

/**
 * Collect style IDs actually referenced from a document part.
 */
inline DocxUsedStyleIds docxCollectUsedStyleIds(const QDomDocument& documentDom)
{
	DocxUsedStyleIds used;
	if (documentDom.isNull())
		return used;

	const QDomNodeList paragraphStyles = documentDom.elementsByTagName("w:pStyle");
	for (int i = 0; i < paragraphStyles.size(); ++i)
	{
		const QString id = paragraphStyles.at(i).toElement().attribute("w:val");
		if (!id.isEmpty())
			used.paragraph.insert(id);
	}

	const QDomNodeList characterStyles = documentDom.elementsByTagName("w:rStyle");
	for (int i = 0; i < characterStyles.size(); ++i)
	{
		const QString id = characterStyles.at(i).toElement().attribute("w:val");
		if (!id.isEmpty())
			used.character.insert(id);
	}

	return used;
}

/**
 * Sort style IDs topologically so parent styles appear before their derived styles.
 * Only IDs present in includedIds are emitted.
 * Cycle detection: if a cycle is encountered (e.g. A -> B -> A), unresolved styles
 * are emitted to guarantee termination and complete output.
 */
inline QList<QString> docxSortStylesTopologically(const QHash<QString, QString>& parentMap, const QSet<QString>& includedIds)
{
	QList<QString> allIds;
	for (const QString& id : parentMap.keys())
	{
		if (includedIds.contains(id))
			allIds.append(id);
	}
	std::sort(allIds.begin(), allIds.end());

	QList<QString> result;
	QSet<QString> resolved;

	while (resolved.size() < allIds.size())
	{
		bool progress = false;
		for (const QString& id : allIds)
		{
			if (resolved.contains(id))
				continue;

			const QString parentId = parentMap.value(id);
			if (parentId.isEmpty() || !parentMap.contains(parentId) || !includedIds.contains(parentId)
			    || parentId == id || resolved.contains(parentId))
			{
				result.append(id);
				resolved.insert(id);
				progress = true;
			}
		}

		if (!progress)
		{
			// Cycle detected; break cycle by emitting the first remaining unresolved style
			for (const QString& id : allIds)
			{
				if (!resolved.contains(id))
				{
					result.append(id);
					resolved.insert(id);
					break;
				}
			}
		}
	}

	return result;
}

inline QList<QString> docxSortStylesTopologically(const QHash<QString, QString>& parentMap)
{
	QSet<QString> allIds;
	for (const QString& id : parentMap.keys())
		allIds.insert(id);
	return docxSortStylesTopologically(parentMap, allIds);
}

/**
 * Extract drop cap settings from a w:framePr element if present.
 * Returns true if w:dropCap is specified, setting hasDropCap and lines accordingly.
 */
inline bool docxParseDropCap(const QDomElement& framePr, bool& hasDropCap, int& lines)
{
	if (framePr.isNull() || !framePr.hasAttribute("w:dropCap"))
		return false;

	QString drop = framePr.attribute("w:dropCap");
	if (drop == "drop" || drop == "margin")
	{
		hasDropCap = true;
		lines = framePr.attribute("w:lines", "2").toInt();
		if (lines < 1)
			lines = 2;
		return true;
	}
	if (drop == "none")
	{
		hasDropCap = false;
		return true;
	}
	return false;
}

#endif // DOCXSTYLEUTILS_H
