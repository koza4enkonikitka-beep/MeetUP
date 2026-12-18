#include "ValidationLogic.h"

#include <QtTest>

class ValidationLogicTest : public QObject
{
    Q_OBJECT
private slots:
    void enterOutsideIsAllowed()
    {
        const auto result = ValidationLogic::evaluate(0, ValidationLogic::Direction::Enter);
        QCOMPARE(result.kind, ScanKind::Allowed);
        QCOMPARE(result.newStatus, 1);
        QCOMPARE(result.entryDelta, 1);
        QCOMPARE(result.exitDelta, 0);
    }

    void repeatedEnterIsOrange()
    {
        const auto result = ValidationLogic::evaluate(1, ValidationLogic::Direction::Enter);
        QCOMPARE(result.kind, ScanKind::WrongDirection);
        QCOMPARE(result.entryDelta, 0);
        QCOMPARE(result.newStatus, 1);
    }

    void exitInsideIsAllowed()
    {
        const auto result = ValidationLogic::evaluate(1, ValidationLogic::Direction::Exit);
        QCOMPARE(result.kind, ScanKind::Allowed);
        QCOMPARE(result.newStatus, 0);
        QCOMPARE(result.exitDelta, 1);
        QCOMPARE(result.entryDelta, 0);
    }

    void exitOutsideIsOrange()
    {
        const auto result = ValidationLogic::evaluate(0, ValidationLogic::Direction::Exit);
        QCOMPARE(result.kind, ScanKind::WrongDirection);
        QCOMPARE(result.exitDelta, 0);
        QCOMPARE(result.newStatus, 0);
    }
};

QTEST_APPLESS_MAIN(ValidationLogicTest)
#include "ValidationLogicTest.moc"

