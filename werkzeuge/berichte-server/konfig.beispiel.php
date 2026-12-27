<?php
// Als konfig.php neben index.php legen (nicht ins Repository). Ohne sie nimmt der
// Empfänger nichts an.
return [
    // Außerhalb des Webroots, für PHP beschreibbar. Der Ordner wird angelegt.
    'ablage' => '/var/lib/tanzturnier-berichte',
    // SHA-256 des Zugangsworts (gibt `berichtleser --schluessel-anlegen` aus).
    'zugang_sha256' => '',
    // Kurze Nachricht bei jedem neuen Bericht; leer: keine.
    'mail_an' => '',
    'mail_von' => 'berichte@tanzturnier.app',
];
