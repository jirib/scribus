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

#include <QHash>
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

#endif
