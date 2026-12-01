/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus
1.3.2 and which is in place.
*/
/***************************************************************************
							 -------------------
	begin                : Fri Nov 27 2026
	copyright            : (C) 2026 by Jiří Bělka
	email                : jirib79@gmail.com
 ***************************************************************************/
#ifndef ODTSTYLEUTILS_H
#define ODTSTYLEUTILS_H

#include <algorithm>
#include <QDomDocument>
#include <QDomElement>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>

/**
 * Resolve the named Scribus style a paragraph or character style should be
 * attached to.
 *
 * LibreOffice normally stores formatting in automatic styles (P1, T1, ...)
 * whose parent-style-name points at a user-visible named style. The importer
 * creates Scribus styles only for the named ones, so imported text has to be
 * linked to the first named ancestor of the expected family.
 *
 * Style values need to expose AttributeValue-like members `styleOrigin`,
 * `styleType`, `displayName` and `parentStyle`, each providing `valid` and
 * `value`. An empty string is returned when no suitable named ancestor exists.
 */
template<typename StyleMap>
bool odtNamedParentStyle(const StyleMap& styles,
                         const QString& styleName,
                         const QString& family,
                         QString& sourceStyleName,
                         QString& importedStyleName,
                         const QString& prefix = QString())
{
	sourceStyleName.clear();
	importedStyleName.clear();

	QSet<QString> visited;
	QString currentName = styleName;
	while (!visited.contains(currentName))
	{
		visited.insert(currentName);
		typename StyleMap::const_iterator it = styles.constFind(currentName);
		if (it == styles.constEnd())
			return false;

		const auto& current = it.value();
		if (current.styleOrigin.valid && current.styleOrigin.value == "styles"
			&& (!current.styleType.valid || current.styleType.value.isEmpty() || current.styleType.value == family))
		{
			sourceStyleName = currentName;
			importedStyleName = current.displayName.valid ? current.displayName.value : currentName;
			if (!prefix.isEmpty())
				importedStyleName.prepend(prefix);
			return true;
		}
		if (!current.parentStyle.valid || current.parentStyle.value.isEmpty())
			return false;
		currentName = current.parentStyle.value;
	}
	return false;
}

template<typename StyleMap>
QString odtNamedParentStyleName(const StyleMap& styles,
                                const QString& styleName,
                                const QString& family,
                                const QString& prefix = QString())
{
	QString sourceName, importedName;
	if (odtNamedParentStyle(styles, styleName, family, sourceName, importedName, prefix))
		return importedName;
	return QString();
}

/**
 * Style names actually referenced by the document body. Automatic styles are
 * included; the caller resolves them to their named ancestors when creating
 * Scribus styles.
 */
struct OdtUsedStyleNames
{
	QSet<QString> paragraph;
	QSet<QString> character;
};

inline void odtMergeUsedStyleNames(OdtUsedStyleNames& target, const OdtUsedStyleNames& other)
{
	target.paragraph.unite(other.paragraph);
	target.character.unite(other.character);
}

inline void odtCollectUsedStyleNamesFromNode(const QDomNode& node, OdtUsedStyleNames& used)
{
	if (node.isElement())
	{
		const QDomElement element = node.toElement();
		const QString textNamespace = QStringLiteral("urn:oasis:names:tc:opendocument:xmlns:text:1.0");
		QString styleName = element.attribute(QStringLiteral("text:style-name"));
		if (styleName.isEmpty() && element.hasAttributeNS(textNamespace, QStringLiteral("style-name")))
			styleName = element.attributeNS(textNamespace, QStringLiteral("style-name"));

		if (!styleName.isEmpty())
		{
			const QString qualifiedName = element.nodeName();
			const QString localName = element.localName();
			const bool isTextElement = element.namespaceURI() == textNamespace;
			const bool isParagraph = qualifiedName == QLatin1String("text:p")
			                         || qualifiedName == QLatin1String("text:h")
			                         || (isTextElement && (localName == QLatin1String("p") || localName == QLatin1String("h")));
			const bool isCharacter = qualifiedName == QLatin1String("text:span")
			                         || qualifiedName == QLatin1String("text:a")
			                         || (isTextElement && (localName == QLatin1String("span") || localName == QLatin1String("a")));
			const bool isListStyle = qualifiedName == QLatin1String("text:list")
			                         || qualifiedName == QLatin1String("text:list-item")
			                         || qualifiedName == QLatin1String("text:section")
			                         || (isTextElement && (localName == QLatin1String("list")
			                                               || localName == QLatin1String("list-item")
			                                               || localName == QLatin1String("section")));

			if (isParagraph)
				used.paragraph.insert(styleName);
			else if (isCharacter)
				used.character.insert(styleName);
			else if (!isListStyle)
			{
				// Unknown element: keep the style in both families so it cannot
				// be filtered out by mistake.
				used.paragraph.insert(styleName);
				used.character.insert(styleName);
			}
		}
	}

	for (QDomNode child = node.firstChild(); !child.isNull(); child = child.nextSibling())
		odtCollectUsedStyleNamesFromNode(child, used);
}

inline OdtUsedStyleNames odtCollectUsedStyleNames(const QDomDocument& documentDom)
{
	OdtUsedStyleNames used;
	if (documentDom.isNull())
		return used;

	odtCollectUsedStyleNamesFromNode(documentDom, used);
	return used;
}

/**
 * Return the named styles needed for the given used style names: the first
 * named ancestor of each automatic style plus its named ancestors of the same
 * family. Cycles are handled by a visited set.
 */
template<typename StyleMap>
QSet<QString> odtNamedStyleClosure(const StyleMap& styles,
                                   const QSet<QString>& usedNames,
                                   const QString& family)
{
	QSet<QString> needed;
	for (const QString& usedName : usedNames)
	{
		QString sourceName;
		QString importedName;
		if (!odtNamedParentStyle(styles, usedName, family, sourceName, importedName))
			continue;

		QSet<QString> visited;
		QString currentName = sourceName;
		while (!currentName.isEmpty() && !visited.contains(currentName))
		{
			visited.insert(currentName);
			typename StyleMap::const_iterator it = styles.constFind(currentName);
			if (it == styles.constEnd())
				break;

			const auto& current = it.value();
			if (!current.styleOrigin.valid || current.styleOrigin.value != "styles")
				break;
			if (current.styleType.valid && !current.styleType.value.isEmpty() && current.styleType.value != family)
				break;

			needed.insert(currentName);
			if (!current.parentStyle.valid || current.parentStyle.value.isEmpty())
				break;

			const QString parentName = current.parentStyle.value;
			typename StyleMap::const_iterator parentIt = styles.constFind(parentName);
			if (parentIt == styles.constEnd())
				break;
			const auto& parent = parentIt.value();
			if (!parent.styleOrigin.valid || parent.styleOrigin.value != "styles")
				break;
			if (parent.styleType.valid && !parent.styleType.value.isEmpty() && parent.styleType.value != family)
				break;
			currentName = parentName;
		}
	}
	return needed;
}

/**
 * Sort named styles so that parents are created before their children.
 */
template<typename StyleMap>
QList<QString> odtSortNamedStylesTopologically(const StyleMap& styles,
                                               const QSet<QString>& includedNames)
{
	QList<QString> allNames = includedNames.values();
	std::sort(allNames.begin(), allNames.end());

	QList<QString> result;
	QSet<QString> resolved;
	while (resolved.size() < allNames.size())
	{
		bool progress = false;
		for (const QString& name : allNames)
		{
			if (resolved.contains(name))
				continue;

			QString parentName;
			typename StyleMap::const_iterator it = styles.constFind(name);
			if (it != styles.constEnd() && it.value().parentStyle.valid)
				parentName = it.value().parentStyle.value;

			if (parentName.isEmpty()
			    || !includedNames.contains(parentName)
			    || !styles.contains(parentName)
			    || parentName == name
			    || resolved.contains(parentName))
			{
				result.append(name);
				resolved.insert(name);
				progress = true;
			}
		}

		if (!progress)
		{
			// A cycle in the style definitions: break it so creation terminates.
			for (const QString& name : allNames)
			{
				if (!resolved.contains(name))
				{
					result.append(name);
					resolved.insert(name);
					break;
				}
			}
		}
	}
	return result;
}

/**
 * ODF stores drop caps as <style:drop-cap style:lines="N"/> inside the
 * paragraph properties element.
 */
inline bool odtParseDropCap(const QDomElement& paragraphProperties, int& lines)
{
	lines = 2;
	if (paragraphProperties.isNull())
		return false;

	const QDomElement dropCap = paragraphProperties.firstChildElement("style:drop-cap");
	if (dropCap.isNull())
		return false;

	lines = dropCap.attribute("style:lines", "2").toInt();
	if (lines < 1)
		lines = 2;
	return true;
}

/**
 * ODF text transforms (fo:text-transform). Only uppercase affects Scribus'
 * all-caps character style flag.
 */
inline bool odtIsUppercaseTransform(const QDomElement& textProperties)
{
	return !textProperties.isNull()
	       && textProperties.attribute("fo:text-transform") == "uppercase";
}

#endif
