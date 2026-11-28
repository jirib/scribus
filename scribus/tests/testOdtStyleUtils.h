#ifndef TEST_ODT_STYLE_UTILS_H
#define TEST_ODT_STYLE_UTILS_H

#include <QtTest/QtTest>

class TestOdtStyleUtils : public QObject
{
	Q_OBJECT

private slots:
	void automaticParagraphStyleResolvesToNamedParent();
	void nestedAutomaticStyleResolvesToNamedParent();
	void automaticCharacterStyleResolvesToNamedParent();
	void nestedAutomaticCharacterStyleResolvesToNamedParent();
	void displayNameAndPrefixAreUsed();
	void sourceStyleNameAndImportedNameAreReturned();
	void namedParentWithoutDisplayNameUsesStyleName();
	void namedAncestorWithWrongFamilyIsSkipped();
	void missingParentReturnsEmptyName();
	void cyclicParentsReturnEmptyName();
};

#endif
