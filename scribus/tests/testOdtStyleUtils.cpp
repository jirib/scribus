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

#ifdef STANDALONE_UNIT_TEST
QTEST_APPLESS_MAIN(TestOdtStyleUtils)
#endif
