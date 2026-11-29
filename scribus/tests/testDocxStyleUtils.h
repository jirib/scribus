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
#ifndef TESTDOCXSTYLEUTILS_H
#define TESTDOCXSTYLEUTILS_H

#include <QObject>

class TestDocxStyleUtils : public QObject
{
	Q_OBJECT

private slots:
	void testImportedStyleName();
	void testOoxmlBooleans();
	void testTopologicalSortBasicHierarchy();
	void testTopologicalSortForwardReference();
	void testTopologicalSortCycleHandling();
	void testTopologicalSortSelfReference();
	void testTopologicalSortSubset();
	void testStyleClosure();
	void testDefaultStyleClosure();
	void testCollectUsedStyleIds();
	void testMergeUsedStyleIds();
	void testReferencedCharStyleIds();
	void testIsRootStyle();
	void testParseDropCap();
	void testXmlStyleExtraction();
};

#endif // TESTDOCXSTYLEUTILS_H
