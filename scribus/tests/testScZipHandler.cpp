#include "testScZipHandler.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "third_party/zip/scribus_zip.h"

namespace
{
bool writeTestFile(const QString& path, const QByteArray& content)
{
	QFile f(path);
	if (!f.open(QIODevice::WriteOnly))
		return false;
	return f.write(content) == content.size();
}
}

void TestScZipHandler::openNonExistentArchiveReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	ScZipHandler handler(false);
	QVERIFY(!handler.open(tempDir.filePath("this_file_does_not_exist.zip")));
}

void TestScZipHandler::openCorruptArchiveReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString corruptZip = tempDir.filePath("corrupt.zip");
	QFile f(corruptZip);
	QVERIFY(f.open(QIODevice::WriteOnly));
	f.write("This is not a zip archive, just plain text garbage.");
	f.close();

	ScZipHandler handler(false);
	QVERIFY(!handler.open(corruptZip));
}

void TestScZipHandler::containsAndReadOnNonExistentFileReturnsFalse()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir);
	QVERIFY(writeTestFile(srcDir + "/exists.txt", "Hello"));

	QString zipPath = tempDir.filePath("test.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(!reader.contains("does_not_exist.txt"));

	QByteArray buf;
	QVERIFY(!reader.read("does_not_exist.txt", buf));
	reader.close();
}

void TestScZipHandler::writeAndReadDirectoryRoundTrip()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/subdir/deep");

	const QByteArray content1 = "Top-level text content in root.";
	const QByteArray content2 = "Second level text in subdirectory.";
	const QByteArray content3 = "<?xml version=\"1.0\"?><data>deep xml</data>";

	QVERIFY(writeTestFile(srcDir + "/file1.txt", content1));
	QVERIFY(writeTestFile(srcDir + "/subdir/file2.txt", content2));
	QVERIFY(writeTestFile(srcDir + "/subdir/deep/file3.xml", content3));

	QString zipPath = tempDir.filePath("roundtrip.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));

	QStringList fileList = reader.files();
	QVERIFY(fileList.contains("file1.txt"));
	QVERIFY(fileList.contains("subdir/file2.txt"));
	QVERIFY(fileList.contains("subdir/deep/file3.xml"));

	QVERIFY(reader.contains("file1.txt"));
	QVERIFY(reader.contains("subdir/file2.txt"));
	QVERIFY(reader.contains("subdir/deep/file3.xml"));

	QByteArray buf1, buf2, buf3;
	QVERIFY(reader.read("file1.txt", buf1));
	QCOMPARE(buf1, content1);

	QVERIFY(reader.read("subdir/file2.txt", buf2));
	QCOMPARE(buf2, content2);

	QVERIFY(reader.read("subdir/deep/file3.xml", buf3));
	QCOMPARE(buf3, content3);

	reader.close();
}

void TestScZipHandler::writeIncludesHiddenFiles()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QVERIFY(QDir().mkpath(srcDir + "/_rels"));

	// OPC packages (XPS, ODF, DOCX, ...) rely on hidden relationship files.
	const QByteArray rels = "<?xml version=\"1.0\"?><Relationships/>";
	QVERIFY(writeTestFile(srcDir + "/_rels/.rels", rels));
	QVERIFY(writeTestFile(srcDir + "/content.xml", "<content/>"));

	QString zipPath = tempDir.filePath("hidden.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.files().contains("_rels/.rels"));
	QVERIFY(reader.contains("_rels/.rels"));

	QByteArray buf;
	QVERIFY(reader.read("_rels/.rels", buf));
	QCOMPARE(buf, rels);
	reader.close();
}

void TestScZipHandler::extractWithSkipPaths()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/nested/dir");

	const QByteArray sampleData = "Data to extract with SkipPaths";
	QVERIFY(writeTestFile(srcDir + "/nested/dir/target.txt", sampleData));

	QString zipPath = tempDir.filePath("extract_skip.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	QString outDir = tempDir.filePath("out");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.extract("nested/dir/target.txt", outDir, ScZipHandler::SkipPaths));
	reader.close();

	QFile extracted(outDir + "/target.txt");
	QVERIFY(extracted.open(QIODevice::ReadOnly));
	QCOMPARE(extracted.readAll(), sampleData);
	extracted.close();
}

void TestScZipHandler::extractWithExtractPaths()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QDir().mkpath(srcDir + "/nested/dir");

	const QByteArray sampleData = "Data to extract with ExtractPaths";
	QVERIFY(writeTestFile(srcDir + "/nested/dir/preserved.txt", sampleData));

	QString zipPath = tempDir.filePath("extract_paths.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	QString outDir = tempDir.filePath("out");
	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.extract("nested/dir/preserved.txt", outDir, ScZipHandler::ExtractPaths));
	reader.close();

	QFile extracted(outDir + "/nested/dir/preserved.txt");
	QVERIFY(extracted.open(QIODevice::ReadOnly));
	QCOMPARE(extracted.readAll(), sampleData);
	extracted.close();
}

void TestScZipHandler::extractDirectoryEntries()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("src");
	QVERIFY(QDir().mkpath(srcDir + "/nested"));
	QVERIFY(writeTestFile(srcDir + "/nested/file.txt", "data"));

	QString zipPath = tempDir.filePath("direntries.zip");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.files().contains("nested/"));

	const QString skipDir = tempDir.filePath("skip");
	const QString keepDir = tempDir.filePath("keep");
	QVERIFY(reader.extract("nested/", skipDir, ScZipHandler::SkipPaths));
	QVERIFY(!QFileInfo::exists(skipDir + "/nested"));
	QVERIFY(reader.extract("nested/", keepDir, ScZipHandler::ExtractPaths));
	QVERIFY(QFileInfo(keepDir + "/nested").isDir());
	reader.close();
}

void TestScZipHandler::readOdtArchive()
{
	QTemporaryDir tempDir;
	QVERIFY(tempDir.isValid());

	QString srcDir = tempDir.filePath("odt");
	QVERIFY(QDir().mkpath(srcDir));
	const QByteArray mimetype = "application/vnd.oasis.opendocument.text";
	QVERIFY(writeTestFile(srcDir + "/mimetype", mimetype));
	QVERIFY(writeTestFile(srcDir + "/content.xml", "<?xml version=\"1.0\"?><office:document-content/>"));
	QVERIFY(writeTestFile(srcDir + "/styles.xml", "<?xml version=\"1.0\"?><office:document-styles/>"));

	QString zipPath = tempDir.filePath("test.odt");
	ScZipHandler writer(true);
	QVERIFY(writer.open(zipPath));
	QVERIFY(writer.write(srcDir));
	writer.close();

	ScZipHandler reader(false);
	QVERIFY(reader.open(zipPath));
	QVERIFY(reader.contains("content.xml"));
	QVERIFY(reader.contains("styles.xml"));
	QVERIFY(reader.contains("mimetype"));

	QByteArray contentXml;
	QVERIFY(reader.read("content.xml", contentXml));
	QVERIFY(contentXml.contains("<office:document-content"));

	QByteArray mime;
	QVERIFY(reader.read("mimetype", mime));
	QCOMPARE(mime.trimmed(), mimetype);

	reader.close();
}
