# Vorkompilierte Köpfe für die großen Ziele: Die Qt-Köpfe werden einmal je Ziel
# gelesen statt für jede Datei neu. Vorgabe nur bei MSVC; die übrigen Bauten
# bleiben ohne, damit fehlende #include dort weiter auffallen.
# Kleine Ziele (vor allem die Tests) lohnen nicht: Der Kopf kostet selbst eine Übersetzung.
if(MSVC)
    set(TZ_PCH_VORGABE ON)
else()
    set(TZ_PCH_VORGABE OFF)
endif()
option(TANZTURNIER_PCH "Große Ziele mit vorkompilierten Köpfen bauen" ${TZ_PCH_VORGABE})

set(TZ_PCH_STD <algorithm> <chrono> <cmath> <functional> <map> <optional> <set> <string> <utility> <vector>)
set(TZ_PCH_CORE <QByteArray> <QCoreApplication> <QDate> <QDateTime> <QDir> <QFile> <QFileInfo> <QHash>
    <QJsonArray> <QJsonDocument> <QJsonObject> <QList> <QObject> <QRegularExpression> <QSet> <QString>
    <QStringList> <QTimer>)
set(TZ_PCH_NETZ <QHostAddress> <QNetworkAccessManager> <QNetworkReply> <QTcpSocket> <QUrl>)
set(TZ_PCH_GUI <QFont> <QFontMetricsF> <QImage> <QPainter>)
set(TZ_PCH_FENSTER <QApplication> <QCheckBox> <QComboBox> <QDialog> <QDialogButtonBox> <QFormLayout>
    <QGroupBox> <QHBoxLayout> <QHeaderView> <QLabel> <QLineEdit> <QListWidget> <QMessageBox> <QPushButton>
    <QSettings> <QTableWidget> <QVBoxLayout> <QWidget>)

# tz_vorkompiliert(<ziel> <liste>...): Listen ohne den Vorsatz TZ_PCH_.
function(tz_vorkompiliert ziel)
    if(NOT TANZTURNIER_PCH)
        return()
    endif()
    set(koepfe "")
    foreach(liste IN LISTS ARGN)
        list(APPEND koepfe ${TZ_PCH_${liste}})
    endforeach()
    target_precompile_headers(${ziel} PRIVATE ${koepfe})
endfunction()
