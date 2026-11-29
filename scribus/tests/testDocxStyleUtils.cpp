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
#include "testDocxStyleUtils.h"

#include <QDomDocument>
#include <QTest>

#include "docxstyleutils.h"

void TestDocxStyleUtils::testImportedStyleName()
{
	QCOMPARE(docxImportedStyleName("Heading1", "heading 1", false, "Frame"), QString("heading 1"));
	QCOMPARE(docxImportedStyleName("Heading1", "heading 1", true, "Frame"), QString("Frame_heading 1"));
	QCOMPARE(docxImportedStyleName("CustomStyle", "", true, "Frame"), QString("Frame_CustomStyle"));
	QCOMPARE(docxImportedStyleName("CustomStyle", "", false, "Frame"), QString("CustomStyle"));
	QCOMPARE(docxImportedStyleName("CustomStyle", "Custom Style", true, ""), QString("Custom Style"));
}

void TestDocxStyleUtils::testOoxmlBooleans()
{
	QVERIFY(docxIsTrue("1"));
	QVERIFY(docxIsTrue("true"));
	QVERIFY(docxIsTrue("ON"));
	QVERIFY(!docxIsTrue("0"));
	QVERIFY(!docxIsTrue("false"));
	QVERIFY(!docxIsTrue("off"));
	QVERIFY(!docxIsTrue(""));

	QDomDocument doc;
	QVERIFY(doc.setContent(
	    QString("<root xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
	            "<w:style w:default=\"1\"/>"
	            "<w:style w:default=\"true\"/>"
	            "<w:style w:default=\"on\"/>"
	            "<w:style w:default=\"0\"/>"
	            "<w:style/>"
	            "</root>")));

	QDomElement root = doc.documentElement();
	QDomElement e1 = root.firstChildElement("w:style");
	QDomElement e2 = e1.nextSiblingElement("w:style");
	QDomElement e3 = e2.nextSiblingElement("w:style");
	QDomElement e4 = e3.nextSiblingElement("w:style");
	QDomElement e5 = e4.nextSiblingElement("w:style");

	QVERIFY(docxIsDefaultStyle(e1));
	QVERIFY(docxIsDefaultStyle(e2));
	QVERIFY(docxIsDefaultStyle(e3));
	QVERIFY(!docxIsDefaultStyle(e4));
	QVERIFY(!docxIsDefaultStyle(e5));
}

void TestDocxStyleUtils::testTopologicalSortBasicHierarchy()
{
	// Hierarchy:
	// Normal -> (none)
	// Heading -> Normal
	// Heading1 -> Heading
	// BodyText -> Normal
	// MiddleParagraph -> BodyText
	QHash<QString, QString> parentMap;
	parentMap.insert("Normal", "");
	parentMap.insert("Heading", "Normal");
	parentMap.insert("Heading1", "Heading");
	parentMap.insert("BodyText", "Normal");
	parentMap.insert("MiddleParagraph", "BodyText");

	const QList<QString> sorted = docxSortStylesTopologically(parentMap);
	QCOMPARE(sorted.size(), 5);

	const int idxNormal = sorted.indexOf("Normal");
	const int idxHeading = sorted.indexOf("Heading");
	const int idxHeading1 = sorted.indexOf("Heading1");
	const int idxBodyText = sorted.indexOf("BodyText");
	const int idxMiddleParagraph = sorted.indexOf("MiddleParagraph");

	QVERIFY(idxNormal >= 0);
	QVERIFY(idxHeading > idxNormal);
	QVERIFY(idxHeading1 > idxHeading);
	QVERIFY(idxBodyText > idxNormal);
	QVERIFY(idxMiddleParagraph > idxBodyText);
}

void TestDocxStyleUtils::testTopologicalSortForwardReference()
{
	// Reproduces Bug #17245 / testing3.docx scenario where Heading1 (line 408)
	// appears in the document before Heading (line 460).
	QHash<QString, QString> parentMap;
	parentMap.insert("Heading1", "Heading");
	parentMap.insert("Heading", "Normal");
	parentMap.insert("Normal", "");

	const QList<QString> sorted = docxSortStylesTopologically(parentMap);
	QCOMPARE(sorted.size(), 3);

	const int idxNormal = sorted.indexOf("Normal");
	const int idxHeading = sorted.indexOf("Heading");
	const int idxHeading1 = sorted.indexOf("Heading1");

	QVERIFY(idxNormal >= 0);
	QVERIFY(idxHeading > idxNormal);
	QVERIFY(idxHeading1 > idxHeading);
}

void TestDocxStyleUtils::testTopologicalSortCycleHandling()
{
	// Mutual cycle: LoopA -> LoopB, LoopB -> LoopA
	QHash<QString, QString> parentMap;
	parentMap.insert("LoopA", "LoopB");
	parentMap.insert("LoopB", "LoopA");
	parentMap.insert("Normal", "");

	const QList<QString> sorted = docxSortStylesTopologically(parentMap);
	QCOMPARE(sorted.size(), 3);
	QVERIFY(sorted.contains("LoopA"));
	QVERIFY(sorted.contains("LoopB"));
	QVERIFY(sorted.contains("Normal"));
}

void TestDocxStyleUtils::testTopologicalSortSelfReference()
{
	QHash<QString, QString> parentMap;
	parentMap.insert("Self", "Self");
	parentMap.insert("Child", "Self");

	const QList<QString> sorted = docxSortStylesTopologically(parentMap);
	QCOMPARE(sorted.size(), 2);
	QVERIFY(sorted.indexOf("Child") > sorted.indexOf("Self"));
}

void TestDocxStyleUtils::testTopologicalSortSubset()
{
	QHash<QString, QString> parentMap;
	parentMap.insert("Normal", "");
	parentMap.insert("Heading", "Normal");
	parentMap.insert("Heading1", "Heading");
	parentMap.insert("Unused", "Normal");

	QSet<QString> needed;
	needed.insert("Heading1");
	needed.insert("Heading");
	needed.insert("Normal");

	const QList<QString> sorted = docxSortStylesTopologically(parentMap, needed);
	QCOMPARE(sorted.size(), 3);
	QCOMPARE(sorted.at(0), QString("Normal"));
	QCOMPARE(sorted.at(1), QString("Heading"));
	QCOMPARE(sorted.at(2), QString("Heading1"));
	QVERIFY(!sorted.contains("Unused"));
}

void TestDocxStyleUtils::testStyleClosure()
{
	QHash<QString, QString> parentMap;
	parentMap.insert("Normal", "");
	parentMap.insert("BodyText", "Normal");
	parentMap.insert("FirstParagraph", "BodyText");
	parentMap.insert("Unused", "Normal");
	parentMap.insert("LoopA", "LoopB");
	parentMap.insert("LoopB", "LoopA");

	QSet<QString> used;
	used.insert("FirstParagraph");
	used.insert("LoopA");

	const QSet<QString> needed = docxStyleClosure(parentMap, used);
	QVERIFY(needed.contains("FirstParagraph"));
	QVERIFY(needed.contains("BodyText"));
	QVERIFY(needed.contains("Normal"));
	QVERIFY(needed.contains("LoopA"));
	QVERIFY(needed.contains("LoopB"));
	QVERIFY(!needed.contains("Unused"));
}

void TestDocxStyleUtils::testDefaultStyleClosure()
{
	QHash<QString, QString> parentMap;
	parentMap.insert("Normal", "");
	parentMap.insert("DefaultBase", "");
	parentMap.insert("DefaultParagraph", "DefaultBase");
	parentMap.insert("Used", "DefaultParagraph");
	parentMap.insert("Unused", "Normal");

	// The importer adds the default style ID before computing the closure.
	QSet<QString> used;
	used.insert("Used");
	used.insert("DefaultParagraph");

	const QSet<QString> needed = docxStyleClosure(parentMap, used);
	QVERIFY(needed.contains("Used"));
	QVERIFY(needed.contains("DefaultParagraph"));
	QVERIFY(needed.contains("DefaultBase"));
	QVERIFY(!needed.contains("Unused"));
}

void TestDocxStyleUtils::testCollectUsedStyleIds()
{
	const QString documentXml =
	    "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
	    "  <w:body>"
	    "    <w:p>"
	    "      <w:pPr><w:pStyle w:val=\"FirstParagraph\"/></w:pPr>"
	    "      <w:r><w:rPr><w:rStyle w:val=\"Emphasis\"/></w:rPr><w:t>x</w:t></w:r>"
	    "    </w:p>"
	    "    <w:p><w:pPr><w:pStyle w:val=\"MiddleParagraph\"/></w:pPr></w:p>"
	    "  </w:body>"
	    "</w:document>";

	QDomDocument doc;
	QVERIFY(doc.setContent(documentXml));

	const DocxUsedStyleIds used = docxCollectUsedStyleIds(doc);
	QCOMPARE(used.paragraph.size(), 2);
	QVERIFY(used.paragraph.contains("FirstParagraph"));
	QVERIFY(used.paragraph.contains("MiddleParagraph"));
	QCOMPARE(used.character.size(), 1);
	QVERIFY(used.character.contains("Emphasis"));
}

void TestDocxStyleUtils::testMergeUsedStyleIds()
{
	DocxUsedStyleIds first;
	first.paragraph.insert("FirstParagraph");
	first.character.insert("Emphasis");

	DocxUsedStyleIds second;
	second.paragraph.insert("HeaderText");
	second.paragraph.insert("FirstParagraph");
	second.character.insert("Strong");

	docxMergeUsedStyleIds(first, second);

	QCOMPARE(first.paragraph.size(), 2);
	QVERIFY(first.paragraph.contains("FirstParagraph"));
	QVERIFY(first.paragraph.contains("HeaderText"));
	QCOMPARE(first.character.size(), 2);
	QVERIFY(first.character.contains("Emphasis"));
	QVERIFY(first.character.contains("Strong"));

	QCOMPARE(second.paragraph.size(), 2);
	QCOMPARE(second.character.size(), 1);
}

void TestDocxStyleUtils::testReferencedCharStyleIds()
{
	QDomDocument doc;
	QVERIFY(doc.setContent(QString(
	    "<w:style xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
	    "  <w:rPr>"
	    "    <w:rStyle w:val=\"Emphasis\"/>"
	    "    <w:rStyle w:val=\"Strong\"/>"
	    "    <w:rStyle/>"
	    "  </w:rPr>"
	    "</w:style>")));

	const QSet<QString> refs = docxReferencedCharStyleIds(doc.documentElement());
	QCOMPARE(refs.size(), 2);
	QVERIFY(refs.contains("Emphasis"));
	QVERIFY(refs.contains("Strong"));
	QVERIFY(docxReferencedCharStyleIds(QDomElement()).isEmpty());
}

void TestDocxStyleUtils::testIsRootStyle()
{
	QHash<QString, QString> idToNameMap;
	idToNameMap.insert("Normal", "Frame_Normal");

	QVERIFY(docxIsRootStyle("", idToNameMap));
	QVERIFY(docxIsRootStyle("NonExistent", idToNameMap));
	QVERIFY(!docxIsRootStyle("Normal", idToNameMap));
}

void TestDocxStyleUtils::testParseDropCap()
{
	QDomDocument doc;
	doc.setContent(QString("<root>"
	                       "<w:framePr xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" w:dropCap=\"drop\" w:lines=\"3\"/>"
	                       "<w:framePr xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" w:dropCap=\"none\"/>"
	                       "<w:framePr xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" w:dropCap=\"margin\" w:lines=\"-1\"/>"
	                       "<w:other/>"
	                       "</root>"));

	QDomElement root = doc.documentElement();
	QDomElement e1 = root.firstChildElement("w:framePr");
	QDomElement e2 = e1.nextSiblingElement("w:framePr");
	QDomElement e3 = e2.nextSiblingElement("w:framePr");
	QDomElement e4 = root.firstChildElement("w:other");

	bool hasDrop = false;
	int lines = 0;

	QVERIFY(docxParseDropCap(e1, hasDrop, lines));
	QCOMPARE(hasDrop, true);
	QCOMPARE(lines, 3);

	QVERIFY(docxParseDropCap(e2, hasDrop, lines));
	QCOMPARE(hasDrop, false);

	QVERIFY(docxParseDropCap(e3, hasDrop, lines));
	QCOMPARE(hasDrop, true);
	QCOMPARE(lines, 2); // clamped from -1

	hasDrop = true;
	lines = 5;
	QVERIFY(!docxParseDropCap(e4, hasDrop, lines));
	QCOMPARE(hasDrop, true);
	QCOMPARE(lines, 5);
}

void TestDocxStyleUtils::testXmlStyleExtraction()
{
	const QString stylesXml =
	    "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
	    "  <w:docDefaults>"
	    "    <w:rPrDefault>"
	    "      <w:rPr><w:rFonts w:ascii=\"Liberation Serif\"/></w:rPr>"
	    "    </w:rPrDefault>"
	    "  </w:docDefaults>"
	    "  <w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\">"
	    "    <w:name w:val=\"Normal\"/>"
	    "    <w:rPr><w:rFonts w:ascii=\"Times New Roman\"/></w:rPr>"
	    "  </w:style>"
	    "  <w:style w:type=\"paragraph\" w:styleId=\"Heading\">"
	    "    <w:name w:val=\"Heading\"/>"
	    "    <w:basedOn w:val=\"Normal\"/>"
	    "  </w:style>"
	    "  <w:style w:type=\"paragraph\" w:styleId=\"FirstParagraph\">"
	    "    <w:name w:val=\"FirstParagraph\"/>"
	    "    <w:basedOn w:val=\"Normal\"/>"
	    "    <w:pPr><w:framePr w:dropCap=\"drop\" w:lines=\"2\"/></w:pPr>"
	    "  </w:style>"
	    "  <w:style w:type=\"paragraph\" w:styleId=\"Unused\">"
	    "    <w:name w:val=\"Unused\"/>"
	    "    <w:basedOn w:val=\"Normal\"/>"
	    "  </w:style>"
	    "  <w:style w:type=\"character\" w:styleId=\"Emphasis\">"
	    "    <w:name w:val=\"Emphasis\"/>"
	    "  </w:style>"
	    "  <w:style w:type=\"character\" w:styleId=\"UnusedChar\">"
	    "    <w:name w:val=\"UnusedChar\"/>"
	    "  </w:style>"
	    "</w:styles>";

	const QString documentXml =
	    "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
	    "  <w:body>"
	    "    <w:p>"
	    "      <w:pPr><w:pStyle w:val=\"FirstParagraph\"/></w:pPr>"
	    "      <w:r><w:rPr><w:rStyle w:val=\"Emphasis\"/></w:rPr><w:t>x</w:t></w:r>"
	    "    </w:p>"
	    "  </w:body>"
	    "</w:document>";

	QDomDocument stylesDoc;
	QVERIFY(stylesDoc.setContent(stylesXml));
	QDomDocument documentDoc;
	QVERIFY(documentDoc.setContent(documentXml));

	QHash<QString, QString> paraParentMap;
	QHash<QString, QString> paraIdToNameMap;
	QHash<QString, QString> charParentMap;
	QHash<QString, QString> charIdToNameMap;
	QHash<QString, QDomElement> paraElements;

	QDomElement root = stylesDoc.documentElement();
	for (QDomElement el = root.firstChildElement("w:style"); !el.isNull(); el = el.nextSiblingElement("w:style"))
	{
		const QString id = el.attribute("w:styleId");
		const QString rawName = el.firstChildElement("w:name").attribute("w:val");
		const QString basedOn = el.firstChildElement("w:basedOn").attribute("w:val");
		if (el.attribute("w:type") == "paragraph")
		{
			paraParentMap.insert(id, basedOn);
			paraIdToNameMap.insert(id, docxImportedStyleName(id, rawName, true, "Frame"));
			paraElements.insert(id, el);
		}
		else if (el.attribute("w:type") == "character")
		{
			charParentMap.insert(id, basedOn);
			charIdToNameMap.insert(id, docxImportedStyleName(id, rawName, true, "Frame"));
		}
	}

	QCOMPARE(paraIdToNameMap.value("Normal"), QString("Frame_Normal"));
	QCOMPARE(paraIdToNameMap.value("FirstParagraph"), QString("Frame_FirstParagraph"));

	const DocxUsedStyleIds used = docxCollectUsedStyleIds(documentDoc);
	QSet<QString> paraIds = used.paragraph;
	paraIds.insert("Normal");
	const QSet<QString> neededParaIds = docxStyleClosure(paraParentMap, paraIds);
	const QSet<QString> neededCharIds = docxStyleClosure(charParentMap, used.character);

	const QList<QString> sortedParaIds = docxSortStylesTopologically(paraParentMap, neededParaIds);
	QCOMPARE(sortedParaIds.size(), 2);
	QCOMPARE(sortedParaIds.first(), QString("Normal"));
	QCOMPARE(sortedParaIds.last(), QString("FirstParagraph"));
	QVERIFY(!sortedParaIds.contains("Unused"));
	QVERIFY(!sortedParaIds.contains("Heading"));

	const QList<QString> sortedCharIds = docxSortStylesTopologically(charParentMap, neededCharIds);
	QCOMPARE(sortedCharIds.size(), 1);
	QCOMPARE(sortedCharIds.first(), QString("Emphasis"));

	QVERIFY(docxIsRootStyle(paraParentMap.value("Normal"), paraIdToNameMap));
	QVERIFY(!docxIsRootStyle(paraParentMap.value("FirstParagraph"), paraIdToNameMap));

	bool hasDrop = false;
	int lines = 0;
	QVERIFY(docxParseDropCap(paraElements.value("FirstParagraph").firstChildElement("w:pPr").firstChildElement("w:framePr"), hasDrop, lines));
	QCOMPARE(hasDrop, true);
	QCOMPARE(lines, 2);
}

#ifdef STANDALONE_UNIT_TEST
QTEST_APPLESS_MAIN(TestDocxStyleUtils)
#endif
