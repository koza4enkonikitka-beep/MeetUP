#include "ValidationLogic.h"

ScanDecision ValidationLogic::evaluate(int currentStatus, Direction direction)
{
    ScanDecision result;

    if (direction == Direction::Enter) {
        if (currentStatus == 0) {
            result.kind = ScanKind::Allowed;
            result.newStatus = 1;
            result.entryDelta = 1;
            result.title = QStringLiteral("Вход разрешён");
            result.message = QStringLiteral("Гость отмечен внутри");
        } else {
            result.kind = ScanKind::WrongDirection;
            result.newStatus = 1;
            result.title = QStringLiteral("Гость уже внутри");
            result.message = QStringLiteral("Повторный вход не учтён");
        }
    } else {
        if (currentStatus == 1) {
            result.kind = ScanKind::Allowed;
            result.newStatus = 0;
            result.exitDelta = 1;
            result.title = QStringLiteral("Выход отмечен");
            result.message = QStringLiteral("Гость отмечен снаружи");
        } else {
            result.kind = ScanKind::WrongDirection;
            result.newStatus = 0;
            result.title = QStringLiteral("Гость ещё не вошёл");
            result.message = QStringLiteral("Сканирование на выход не учтено");
        }
    }

    return result;
}

