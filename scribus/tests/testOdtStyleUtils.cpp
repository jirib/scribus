#include "testOdtStyleUtils.h"

#include "odtstyleutils.h"
#include "scribusstructs.h"

namespace
{

struct Style
{
	AttributeValue styleOrigin;
	AttributeValue styleType;
	AttributeValue displayName;
	AttributeValue parentStyle;
};

using StyleMap = QHash<QString, Style>;

Style makeStyle(const QString& origin, const QString& type, const QString& displayName, const QString& parent)
{
	Style style;
	style.styleOrigin = AttributeValue(origin);
	style.styleType = AttributeValue(type);
	style.displayName = AttributeValue(displayName);
	style.parentStyle = AttributeValue(parent);
	return style;
}

// Mirrors the relevant part of the styles used by the ODT reproducer:
// P1/P2 -> Contents_20_1 ("Contents 1"), PStandard -> Standard,
// T1/T2 -> Strong_20_Emphasis ("Strong Emphasis").
StyleMap testStyles()
{
	StyleMap styles;
	styles.insert("standard", makeStyle("styles", "paragraph", "Default Paragraph Style", QString()));
	styles.insert("Standard", makeStyle("styles", "paragraph", QString(), QString()));
	styles.insert("Index", makeStyle("styles", "paragraph", QString(), "standard"));
	styles.insert("Contents_20_1", makeStyle("styles", "paragraph", "Contents 1", "Index"));
	styles.insert("P1", makeStyle("auto", "paragraph", QString(), "Contents_20_1"));
	styles.insert("P2", makeStyle("auto", "paragraph", QString(), "P1"));
	styles.insert("PStandard", makeStyle("auto", "paragraph", QString(), "Standard"));
	styles.insert("Strong_20_Emphasis", makeStyle("styles", "text", "Strong Emphasis", QString()));
	styles.insert("Emphasis", makeStyle("styles", "text", QString(), QString()));
	styles.insert("T1", makeStyle("auto", "text", QString(), "Strong_20_Emphasis"));
	styles.insert("T2", makeStyle("auto", "text", QString(), "T1"));
	styles.insert("OrphanText", makeStyle("styles", "text", "Orphan", QString()));
	styles.insert("WrongFamily", makeStyle("styles", "paragraph", "Wrong", "Strong_20_Emphasis"));
	styles.insert("T3", makeStyle("auto", "text", QString(), "WrongFamily"));
	styles.insert("Missing", makeStyle("auto", "paragraph", QString(), "DoesNotExist"));
	styles.insert("LoopA", makeStyle("auto", "paragraph", QString(), "LoopB"));
	styles.insert("LoopB", makeStyle("auto", "paragraph", QString(), "LoopA"));
	return styles;
}

} // namespace

void TestOdtStyleUtils::automaticParagraphStyleResolvesToNamedParent()
{
	const StyleMap styles = testStyles();
	QCOMPARE(odtNamedParentStyleName(styles, "P1", "paragraph"), QString("Contents 1"));
}

void TestOdtStyleUtils::nestedAutomaticStyleResolvesToNamedParent()
{
	const StyleMap styles = testStyles();
	QCOMPARE(odtNamedParentStyleName(styles, "P2", "paragraph"), QString("Contents 1"));
}

void TestOdtStyleUtils::automaticCharacterStyleResolvesToNamedParent()
{
	const StyleMap styles = testStyles();
	QCOMPARE(odtNamedParentStyleName(styles, "T1", "text"), QString("Strong Emphasis"));
	QCOMPARE(odtNamedParentStyleName(styles, "Emphasis", "text"), QString("Emphasis"));
}

void TestOdtStyleUtils::nestedAutomaticCharacterStyleResolvesToNamedParent()
{
	const StyleMap styles = testStyles();
	QCOMPARE(odtNamedParentStyleName(styles, "T2", "text"), QString("Strong Emphasis"));
}

void TestOdtStyleUtils::displayNameAndPrefixAreUsed()
{
	const StyleMap styles = testStyles();
	QCOMPARE(odtNamedParentStyleName(styles, "P1", "paragraph", "Frame_"), QString("Frame_Contents 1"));
	QCOMPARE(odtNamedParentStyleName(styles, "Emphasis", "text", "Frame_"), QString("Frame_Emphasis"));
}

void TestOdtStyleUtils::sourceStyleNameAndImportedNameAreReturned()
{
	const StyleMap styles = testStyles();
	QString sourceName;
	QString importedName;

	QVERIFY(odtNamedParentStyle(styles, "P1", "paragraph", sourceName, importedName, "Frame_"));
	QCOMPARE(sourceName, QString("Contents_20_1"));
	QCOMPARE(importedName, QString("Frame_Contents 1"));

	QVERIFY(odtNamedParentStyle(styles, "T2", "text", sourceName, importedName));
	QCOMPARE(sourceName, QString("Strong_20_Emphasis"));
	QCOMPARE(importedName, QString("Strong Emphasis"));
}

void TestOdtStyleUtils::namedParentWithoutDisplayNameUsesStyleName()
{
	const StyleMap styles = testStyles();
	QCOMPARE(odtNamedParentStyleName(styles, "PStandard", "paragraph"), QString("Standard"));
	QCOMPARE(odtNamedParentStyleName(styles, "PStandard", "paragraph", "Frame_"), QString("Frame_Standard"));
}

void TestOdtStyleUtils::namedAncestorWithWrongFamilyIsSkipped()
{
	const StyleMap styles = testStyles();
	QCOMPARE(odtNamedParentStyleName(styles, "T3", "text"), QString("Strong Emphasis"));
	QCOMPARE(odtNamedParentStyleName(styles, "Contents_20_1", "text"), QString());
	QCOMPARE(odtNamedParentStyleName(styles, "OrphanText", "paragraph"), QString());
}

void TestOdtStyleUtils::missingParentReturnsEmptyName()
{
	const StyleMap styles = testStyles();
	QCOMPARE(odtNamedParentStyleName(styles, "Missing", "paragraph"), QString());
	QCOMPARE(odtNamedParentStyleName(styles, "Unknown", "paragraph"), QString());
}

void TestOdtStyleUtils::cyclicParentsReturnEmptyName()
{
	const StyleMap styles = testStyles();
	QCOMPARE(odtNamedParentStyleName(styles, "LoopA", "paragraph"), QString());
}

void TestOdtStyleUtils::usedStyleNamesAreCollectedByFamily()
{
	QDomDocument document;
	QDomDocument::ParseResult result = document.setContent(QStringLiteral(
		"<office:document-content"
		" xmlns:office='urn:oasis:names:tc:opendocument:xmlns:office:1.0'"
		" xmlns:text='urn:oasis:names:tc:opendocument:xmlns:text:1.0'>"
		"<office:body><office:text>"
		"<text:p text:style-name='P1'/>"
		"<text:h text:style-name='Heading1'/>"
		"<text:span text:style-name='T1'/>"
		"<text:a text:style-name='T2'/>"
		"<text:list text:style-name='ListStyle'><text:list-item><text:p text:style-name='P2'/></text:list-item></text:list>"
		"</office:text></office:body></office:document-content>"));
	QVERIFY(result);

	const OdtUsedStyleNames used = odtCollectUsedStyleNames(document);
	QVERIFY(used.paragraph.contains(QStringLiteral("P1")));
	QVERIFY(used.paragraph.contains(QStringLiteral("P2")));
	QVERIFY(used.paragraph.contains(QStringLiteral("Heading1")));
	QVERIFY(used.character.contains(QStringLiteral("T1")));
	QVERIFY(used.character.contains(QStringLiteral("T2")));
	QVERIFY(!used.paragraph.contains(QStringLiteral("T1")));
	QVERIFY(!used.character.contains(QStringLiteral("P1")));
	QVERIFY(!used.paragraph.contains(QStringLiteral("ListStyle")));
}

void TestOdtStyleUtils::namedStyleClosureIncludesAncestors()
{
	const StyleMap styles = testStyles();
	QSet<QString> usedNames;
	usedNames.insert(QStringLiteral("P1"));
	usedNames.insert(QStringLiteral("T1"));
	usedNames.insert(QStringLiteral("LoopA"));

	const QSet<QString> paragraphNames = odtNamedStyleClosure(styles, usedNames, QStringLiteral("paragraph"));
	QSet<QString> expectedParagraphNames;
	expectedParagraphNames.insert(QStringLiteral("Contents_20_1"));
	expectedParagraphNames.insert(QStringLiteral("Index"));
	expectedParagraphNames.insert(QStringLiteral("standard"));
	QCOMPARE(paragraphNames, expectedParagraphNames);

	const QSet<QString> characterNames = odtNamedStyleClosure(styles, usedNames, QStringLiteral("text"));
	QSet<QString> expectedCharacterNames;
	expectedCharacterNames.insert(QStringLiteral("Strong_20_Emphasis"));
	QCOMPARE(characterNames, expectedCharacterNames);
}

void TestOdtStyleUtils::namedStylesAreSortedWithParentsFirst()
{
	const StyleMap styles = testStyles();
	QSet<QString> includedNames;
	includedNames.insert(QStringLiteral("Contents_20_1"));
	includedNames.insert(QStringLiteral("Index"));
	includedNames.insert(QStringLiteral("standard"));

	const QList<QString> sorted = odtSortNamedStylesTopologically(styles, includedNames);
	QCOMPARE(sorted.size(), 3);
	QVERIFY(sorted.indexOf(QStringLiteral("standard")) < sorted.indexOf(QStringLiteral("Index")));
	QVERIFY(sorted.indexOf(QStringLiteral("Index")) < sorted.indexOf(QStringLiteral("Contents_20_1")));
}

void TestOdtStyleUtils::dropCapIsParsedFromParagraphProperties()
{
	QDomDocument document;
	QDomDocument::ParseResult result = document.setContent(QStringLiteral(
		"<style:paragraph-properties xmlns:style='urn:oasis:names:tc:opendocument:xmlns:style:1.0'>"
		"<style:drop-cap style:lines='3'/>"
		"</style:paragraph-properties>"));
	QVERIFY(result);

	int lines = 0;
	QVERIFY(odtParseDropCap(document.documentElement(), lines));
	QCOMPARE(lines, 3);

	QDomDocument noDropCap;
	result = noDropCap.setContent(QStringLiteral(
		"<style:paragraph-properties xmlns:style='urn:oasis:names:tc:opendocument:xmlns:style:1.0'/>"));
	QVERIFY(result);
	QVERIFY(!odtParseDropCap(noDropCap.documentElement(), lines));
}

void TestOdtStyleUtils::uppercaseTransformIsDetected()
{
	QDomDocument document;
	QDomDocument::ParseResult result = document.setContent(QStringLiteral(
		"<style:text-properties"
		" xmlns:style='urn:oasis:names:tc:opendocument:xmlns:style:1.0'"
		" xmlns:fo='urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0'"
		" fo:text-transform='uppercase'/>"));
	QVERIFY(result);
	QVERIFY(odtIsUppercaseTransform(document.documentElement()));

	result = document.setContent(QStringLiteral(
		"<style:text-properties"
		" xmlns:style='urn:oasis:names:tc:opendocument:xmlns:style:1.0'"
		" xmlns:fo='urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0'"
		" fo:text-transform='none'/>"));
	QVERIFY(result);
	QVERIFY(!odtIsUppercaseTransform(document.documentElement()));
}

#ifdef STANDALONE_UNIT_TEST
QTEST_APPLESS_MAIN(TestOdtStyleUtils)
#endif
