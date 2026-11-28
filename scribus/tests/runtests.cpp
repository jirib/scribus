
#include <QtTest/QtTest>
//#include "testGlyphStore.h"
//#include "testIndex.h"
#include "testOdtStyleUtils.h"
#include "testStoryText.h"
#include "runtests.h"

int RunTests::runTests(const QStringList& args)
{ 
	QList<QByteArray> argStorage;
	QList<char *> argPointers;
	argStorage.reserve(args.count());
	argPointers.reserve(args.count());
	for (const QString& arg : args)
	{
		argStorage.append(arg.toLocal8Bit());
		argPointers.append(argStorage.last().data());
	}

	QList<QObject *> testObjects;
//	testObjects << new TestGlyphStore();
	testObjects << new TestOdtStyleUtils();
	testObjects << new TestStoryText();
//	testObjects << new TestIndex();
	int failed = 0;
	for (int i = 0; i < testObjects.count(); ++i)
	{
		int rc = QTest::qExec(testObjects[i], argPointers.count(), argPointers.data());
		if (rc != 0)
		{
			qDebug() << "          <<<<<<<<<< FAIL!" << rc << ">>>>>>>>>";
			++failed;
		}
	}
	return failed;
}
