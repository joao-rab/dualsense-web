# SPDX-License-Identifier: GPL-3.0-or-later

# Generates i18n.h with languages, PS5 notifications, and log messages (en, pt, es, fr, de).
import re, sys
LANGS = ["en","pt","es","fr","de"]

NOTIFY = [
 ("MSG_READY", "Panel ready at the PS5 IP, port 3333.", "Painel pronto no IP da PS5, porta 3333.", "Panel listo en la IP de la PS5, puerto 3333.", "Panneau prêt sur l'IP de la PS5, port 3333.", "Panel bereit unter der IP der PS5, Port 3333."),
 ("MSG_PORT_BUSY", "Port 3333 is busy. Close the previous version or restart the console.", "Porta 3333 ocupada. Encerre a versão anterior ou reinicie o console.", "El puerto 3333 está ocupado. Cierra la versión anterior o reinicia la consola.", "Le port 3333 est occupé. Fermez la version précédente ou redémarrez la console.", "Port 3333 ist belegt. Beende die vorherige Version oder starte die Konsole neu."),
 ("MSG_EXIT", "DualSense Web closed. Port 3333 released.", "DualSense Web encerrado. Porta 3333 liberada.", "DualSense Web cerrado. Puerto 3333 liberado.", "DualSense Web fermé. Port 3333 libéré.", "DualSense Web beendet. Port 3333 freigegeben."),
 ("MSG_APPLIED", "Deadzone applied · L %d / R %d", "Deadzone aplicada · L %d / R %d", "Zona muerta aplicada · L %d / R %d", "Zone morte appliquée · L %d / R %d", "Deadzone angewendet · L %d / R %d"),
 ("MSG_SAVED_ON", "Settings saved · L %d / R %d · auto-apply on", "Valores salvos · L %d / R %d · automático ligado", "Ajustes guardados · L %d / R %d · automático activado", "Réglages enregistrés · L %d / R %d · auto activé", "Einstellungen gespeichert · L %d / R %d · Automatik an"),
 ("MSG_SAVED_OFF", "Settings saved · L %d / R %d · auto-apply off", "Valores salvos · L %d / R %d · automático desligado", "Ajustes guardados · L %d / R %d · automático desactivado", "Réglages enregistrés · L %d / R %d · auto désactivé", "Einstellungen gespeichert · L %d / R %d · Automatik aus"),
 ("MSG_AUTO", "Deadzone loaded automatically · L %d / R %d", "Deadzone carregada automaticamente · L %d / R %d", "Zona muerta cargada automáticamente · L %d / R %d", "Zone morte chargée automatiquement · L %d / R %d", "Deadzone automatisch geladen · L %d / R %d"),
 ("MSG_AUTO_FAIL", "Could not apply the deadzone automatically. Open the panel.", "Não foi possível aplicar a deadzone automaticamente. Abra o painel.", "No se pudo aplicar la zona muerta automáticamente. Abre el panel.", "Impossible d'appliquer la zone morte automatiquement. Ouvrez le panneau.", "Deadzone konnte nicht automatisch angewendet werden. Öffne das Panel."),
 ("MSG_FW_UNVERIFIED", "Firmware %s has not been tested yet. It may not work as expected.", "Firmware %s ainda não foi testado. Pode não funcionar como esperado.", "El firmware %s aún no se ha probado. Puede que no funcione como se espera.", "Le firmware %s n'a pas encore été testé. Il peut ne pas fonctionner comme prévu.", "Firmware %s wurde noch nicht getestet. Es funktioniert eventuell nicht wie erwartet."),
]

LOGS = [
 ("L_STARTED", "DualSense Web v%s started (standalone ELF, kernel reads).", "DualSense Web v%s iniciado (ELF avulso, leitura via kernel).", "DualSense Web v%s iniciado (ELF independiente, lectura vía kernel).", "DualSense Web v%s démarré (ELF autonome, lecture via le noyau).", "DualSense Web v%s gestartet (eigenständiges ELF, Lesen über den Kernel)."),
 ("L_FW", "Console firmware: %s.", "Firmware do console: %s.", "Firmware de la consola: %s.", "Firmware de la console : %s.", "Konsolen-Firmware: %s."),
 ("L_FW_PROFILE_OK", "[fw] Profile %s (verified).", "[fw] Perfil %s (verificado).", "[fw] Perfil %s (verificado).", "[fw] Profil %s (vérifié).", "[fw] Profil %s (geprüft)."),
 ("L_FW_PROFILE_GENERIC", "[fw] No verified profile for %s: using the generic one (12.00 values). Not tested on this firmware.", "[fw] Sem perfil verificado para %s: usando o genérico (valores do 12.00). Não testado neste firmware.", "[fw] Sin perfil verificado para %s: se usa el genérico (valores de 12.00). No probado en este firmware.", "[fw] Aucun profil vérifié pour %s : profil générique utilisé (valeurs 12.00). Non testé sur ce firmware.", "[fw] Kein geprüftes Profil für %s: generisches Profil (Werte von 12.00). Auf dieser Firmware nicht getestet."),
 ("L_FW_OFFSET_DIFF", "[fw] %s at +0x%lx; the profile expected +0x%lx (resolved by symbol, still usable).", "[fw] %s em +0x%lx; o perfil esperava +0x%lx (resolvido por símbolo, segue utilizável).", "[fw] %s en +0x%lx; el perfil esperaba +0x%lx (resuelto por símbolo, sigue siendo utilizable).", "[fw] %s à +0x%lx ; le profil attendait +0x%lx (résolu par symbole, reste utilisable).", "[fw] %s bei +0x%lx; das Profil erwartete +0x%lx (per Symbol aufgelöst, weiter nutzbar)."),
 ("L_FW_LAYOUT_BAD", "[fw] The profile's sample layout cannot be used by the hook (offsets above 127).", "[fw] O layout de amostra do perfil não serve para o hook (offsets acima de 127).", "[fw] El formato de muestra del perfil no sirve para el hook (offsets mayores que 127).", "[fw] La structure d'échantillon du profil est inutilisable par le hook (offsets au-delà de 127).", "[fw] Das Sample-Layout des Profils ist für den Hook unbrauchbar (Offsets über 127)."),
 ("L_KILL_OLD", "Closing previous instance (pid %d).", "Encerrando instância anterior (pid %d).", "Cerrando la instancia anterior (pid %d).", "Fermeture de l'instance précédente (pid %d).", "Beende vorherige Instanz (PID %d)."),
 ("L_PORT_ERR", "Port %d: errno %d (%s).", "Porta %d: errno %d (%s).", "Puerto %d: errno %d (%s).", "Port %d : errno %d (%s).", "Port %d: errno %d (%s)."),
 ("L_HTTP", "HTTP server on port %d.", "Servidor HTTP na porta %d.", "Servidor HTTP en el puerto %d.", "Serveur HTTP sur le port %d.", "HTTP-Server auf Port %d."),
 ("L_NO_SHELL", "SceShellUI not found. Retrying in 3 s.", "SceShellUI não encontrada. Nova tentativa em 3 s.", "SceShellUI no encontrada. Nuevo intento en 3 s.", "SceShellUI introuvable. Nouvel essai dans 3 s.", "SceShellUI nicht gefunden. Neuer Versuch in 3 s."),
 ("L_NO_LIB", "libScePad not found in SceShellUI. Retrying in 3 s.", "libScePad não localizada na SceShellUI. Nova tentativa em 3 s.", "libScePad no encontrada en SceShellUI. Nuevo intento en 3 s.", "libScePad introuvable dans SceShellUI. Nouvel essai dans 3 s.", "libScePad in SceShellUI nicht gefunden. Neuer Versuch in 3 s."),
 ("L_NO_LIB_BASE", "libScePad base unavailable. Retrying in 3 s.", "Base da libScePad indisponível. Nova tentativa em 3 s.", "Base de libScePad no disponible. Nuevo intento en 3 s.", "Base de libScePad indisponible. Nouvel essai dans 3 s.", "Basis von libScePad nicht verfügbar. Neuer Versuch in 3 s."),
 ("L_SHELL", "SceShellUI pid %d, libScePad at 0x%lx.", "SceShellUI pid %d, libScePad em 0x%lx.", "SceShellUI pid %d, libScePad en 0x%lx.", "SceShellUI pid %d, libScePad à 0x%lx.", "SceShellUI PID %d, libScePad bei 0x%lx."),
 ("L_PAD_FOUND", "Real controller found at 0x%lx (offset 0x%lx, range %d).", "Controle real localizado em 0x%lx (offset 0x%lx, variação %d).", "Mando real encontrado en 0x%lx (offset 0x%lx, variación %d).", "Manette réelle trouvée à 0x%lx (offset 0x%lx, amplitude %d).", "Echter Controller gefunden bei 0x%lx (Offset 0x%lx, Spanne %d)."),
 ("L_NO_MOTION", "No movement detected. Move both sticks.", "Não detectei movimento. Mova os dois analógicos.", "No se detectó movimiento. Mueve los dos sticks.", "Aucun mouvement détecté. Bougez les deux sticks.", "Keine Bewegung erkannt. Bewege beide Sticks."),
 ("L_PAD_SEEN", "Controller seen. Move both sticks to confirm.", "Controle visto. Mova os dois analógicos para confirmar.", "Mando visto. Mueve los dos sticks para confirmar.", "Manette repérée. Bougez les deux sticks pour confirmer.", "Controller gesehen. Bewege beide Sticks zur Bestätigung."),
 ("L_PAD_SEARCH", "Looking for the DualSense in memory. Move the sticks.", "Procurando o DualSense na memória. Mova os analógicos.", "Buscando el DualSense en la memoria. Mueve los sticks.", "Recherche de la DualSense en mémoire. Bougez les sticks.", "Suche den DualSense im Speicher. Bewege die Sticks."),
 ("L_READ_FAIL", "Failed to read the sample. Searching for the controller again.", "Falha ao ler a amostra. Procurando o controle de novo.", "Error al leer la muestra. Buscando el mando de nuevo.", "Échec de lecture de l'échantillon. Nouvelle recherche de la manette.", "Sample konnte nicht gelesen werden. Suche den Controller erneut."),
 ("L_DISCONNECTED", "The sample says the controller is disconnected.", "A amostra indica controle desconectado.", "La muestra indica que el mando está desconectado.", "L'échantillon indique une manette déconnectée.", "Das Sample meldet einen getrennten Controller."),
 ("L_STALE", "The sample stopped updating. Searching for the controller again.", "A amostra parou de atualizar. Procurando o controle de novo.", "La muestra dejó de actualizarse. Buscando el mando de nuevo.", "L'échantillon ne se met plus à jour. Nouvelle recherche de la manette.", "Das Sample wird nicht mehr aktualisiert. Suche den Controller erneut."),
 ("L_LIVE", "Controller detected. Reading all four axes.", "Controle detectado. Leitura dos quatro eixos ativa.", "Mando detectado. Lectura de los cuatro ejes activa.", "Manette détectée. Lecture des quatre axes active.", "Controller erkannt. Alle vier Achsen werden gelesen."),
 ("L_MEASURE_REQ", "Measurement requested. Release both sticks.", "Medição solicitada. Solte os dois analógicos.", "Medición solicitada. Suelta los dos sticks.", "Mesure demandée. Relâchez les deux sticks.", "Messung angefordert. Lass beide Sticks los."),
 ("L_MEASURE_FEW", "Measurement ended with only %d valid samples.", "Medição encerrada com apenas %d amostras válidas.", "Medición terminada con solo %d muestras válidas.", "Mesure terminée avec seulement %d échantillons valides.", "Messung mit nur %d gültigen Messwerten beendet."),
 ("L_MEASURE_MOVE", "Too much movement while resting. Repeat with the sticks released.", "Oscilação alta durante o repouso. Repita com os analógicos soltos.", "Demasiado movimiento en reposo. Repite con los sticks sueltos.", "Trop de mouvement au repos. Recommencez sticks relâchés.", "Zu viel Bewegung in Ruhe. Mit losgelassenen Sticks wiederholen."),
 ("L_MEASURE_REST", "Rest: %d samples. Average LX=%d LY=%d RX=%d RY=%d.", "Repouso: %d amostras. Média LX=%d LY=%d RX=%d RY=%d.", "Reposo: %d muestras. Media LX=%d LY=%d RX=%d RY=%d.", "Repos : %d échantillons. Moyenne LX=%d LY=%d RX=%d RY=%d.", "Ruhe: %d Messwerte. Mittel LX=%d LY=%d RX=%d RY=%d."),
 ("L_MEASURE_SUGGEST", "Suggested deadzone: left %d/127, right %d/127.", "Deadzone sugerida: esquerda %d/127, direita %d/127.", "Zona muerta sugerida: izquierda %d/127, derecha %d/127.", "Zone morte suggérée : gauche %d/127, droite %d/127.", "Empfohlene Deadzone: links %d/127, rechts %d/127."),
 ("L_QUIT_REQ", "Shutdown requested from the panel.", "Encerramento solicitado pelo painel.", "Cierre solicitado desde el panel.", "Arrêt demandé depuis le panneau.", "Beenden über das Panel angefordert."),
 ("L_CLOSING", "Shutting down: closing port %d.", "Encerrando: fechando a porta %d.", "Cerrando: liberando el puerto %d.", "Arrêt : fermeture du port %d.", "Beende: schließe Port %d."),
 ("L_DZ_THR_FAIL", "[dz] Failed to update the thresholds.", "[dz] Falha ao atualizar limiares.", "[dz] Error al actualizar los umbrales.", "[dz] Échec de la mise à jour des seuils.", "[dz] Schwellwerte konnten nicht aktualisiert werden."),
 ("L_DZ_THR_OK", "[dz] Thresholds updated: L=%d R=%d.", "[dz] Limiares atualizados: L=%d R=%d.", "[dz] Umbrales actualizados: L=%d R=%d.", "[dz] Seuils mis à jour : L=%d R=%d.", "[dz] Schwellwerte aktualisiert: L=%d R=%d."),
 ("L_DZ_STUB_FAIL", "[dz] Failed to write/verify the stub in the cave.", "[dz] Falha ao escrever/verificar o stub na cave.", "[dz] Error al escribir/verificar el stub en la cave.", "[dz] Échec d'écriture/vérification du stub dans la cave.", "[dz] Stub in der Cave konnte nicht geschrieben/geprüft werden."),
 ("L_DZ_RANGE", "[dz] Function %d out of rel32 range; rolling back.", "[dz] Função %d fora de alcance rel32; desfazendo.", "[dz] Función %d fuera del alcance rel32; deshaciendo.", "[dz] Fonction %d hors de portée rel32 ; annulation.", "[dz] Funktion %d außerhalb der rel32-Reichweite; mache rückgängig."),
 ("L_DZ_HOOK_FAIL", "[dz] Hook failed for function %d; rolling back.", "[dz] Falha no hook da função %d; desfazendo.", "[dz] Falló el hook de la función %d; deshaciendo.", "[dz] Échec du hook de la fonction %d ; annulation.", "[dz] Hook für Funktion %d fehlgeschlagen; mache rückgängig."),
 ("L_DZ_APPLIED", "[dz] Inline hook applied to the game (L=%d R=%d, %d functions).", "[dz] Inline hook aplicado no jogo (L=%d R=%d, %d funções).", "[dz] Inline hook aplicado al juego (L=%d R=%d, %d funciones).", "[dz] Inline hook appliqué au jeu (L=%d R=%d, %d fonctions).", "[dz] Inline-Hook im Spiel angewendet (L=%d R=%d, %d Funktionen)."),
 ("L_DZ_OFF_WARN", "[dz] Disabled WITH WARNINGS (check the thunks).", "[dz] Desativado COM AVISOS (conferir thunks).", "[dz] Desactivado CON AVISOS (revisar los thunks).", "[dz] Désactivé AVEC AVERTISSEMENTS (vérifier les thunks).", "[dz] Deaktiviert MIT WARNUNGEN (Thunks prüfen)."),
 ("L_DZ_OFF", "[dz] Disabled; original thunks restored.", "[dz] Desativado; thunks originais restaurados.", "[dz] Desactivado; thunks originales restaurados.", "[dz] Désactivé ; thunks d'origine restaurés.", "[dz] Deaktiviert; ursprüngliche Thunks wiederhergestellt."),
 ("L_CFG_MISSING", "[cfg] %s does not exist yet (auto-apply off).", "[cfg] %s não existe ainda (automático desligado).", "[cfg] %s aún no existe (automático desactivado).", "[cfg] %s n'existe pas encore (auto désactivé).", "[cfg] %s existiert noch nicht (Automatik aus)."),
 ("L_CFG_READ_ON", "[cfg] Loaded: auto-apply ON, L=%d R=%d, language %s.", "[cfg] Lido: automático LIGADO, L=%d R=%d, idioma %s.", "[cfg] Leído: automático ACTIVADO, L=%d R=%d, idioma %s.", "[cfg] Lu : auto ACTIVÉ, L=%d R=%d, langue %s.", "[cfg] Geladen: Automatik AN, L=%d R=%d, Sprache %s."),
 ("L_CFG_READ_OFF", "[cfg] Loaded: auto-apply off, L=%d R=%d, language %s.", "[cfg] Lido: automático desligado, L=%d R=%d, idioma %s.", "[cfg] Leído: automático desactivado, L=%d R=%d, idioma %s.", "[cfg] Lu : auto désactivé, L=%d R=%d, langue %s.", "[cfg] Geladen: Automatik aus, L=%d R=%d, Sprache %s."),
 ("L_CFG_WRITE_FAIL", "[cfg] Could not write %s (errno %d).", "[cfg] Não consegui gravar %s (errno %d).", "[cfg] No se pudo escribir %s (errno %d).", "[cfg] Impossible d'écrire %s (errno %d).", "[cfg] %s konnte nicht geschrieben werden (errno %d)."),
 ("L_CFG_SAVED_ON", "[cfg] Saved: auto-apply ON, L=%d R=%d, language %s.", "[cfg] Salvo: automático LIGADO, L=%d R=%d, idioma %s.", "[cfg] Guardado: automático ACTIVADO, L=%d R=%d, idioma %s.", "[cfg] Enregistré : auto ACTIVÉ, L=%d R=%d, langue %s.", "[cfg] Gespeichert: Automatik AN, L=%d R=%d, Sprache %s."),
 ("L_CFG_SAVED_OFF", "[cfg] Saved: auto-apply off, L=%d R=%d, language %s.", "[cfg] Salvo: automático desligado, L=%d R=%d, idioma %s.", "[cfg] Guardado: automático desactivado, L=%d R=%d, idioma %s.", "[cfg] Enregistré : auto désactivé, L=%d R=%d, langue %s.", "[cfg] Gespeichert: Automatik aus, L=%d R=%d, Sprache %s."),
 ("L_AUTO_OPEN_GAME", "[auto] Applied to the open game (pid %d).", "[auto] Aplicado no jogo aberto (pid %d).", "[auto] Aplicado al juego abierto (pid %d).", "[auto] Appliqué au jeu ouvert (pid %d).", "[auto] Auf das geöffnete Spiel angewendet (PID %d)."),
 ("L_AUTO_NEW_GAME", "[auto] New game: applying L=%d R=%d in %d s.", "[auto] Jogo novo: aplicando L=%d R=%d em %d s.", "[auto] Juego nuevo: aplicando L=%d R=%d en %d s.", "[auto] Nouveau jeu : application L=%d R=%d dans %d s.", "[auto] Neues Spiel: wende L=%d R=%d in %d s an."),
 ("L_AUTO_OK", "[auto] Deadzone applied by itself to the game (pid %d).", "[auto] Deadzone aplicada sozinha no jogo (pid %d).", "[auto] Zona muerta aplicada sola al juego (pid %d).", "[auto] Zone morte appliquée seule au jeu (pid %d).", "[auto] Deadzone selbstständig im Spiel angewendet (PID %d)."),
 ("L_AUTO_FAIL", "[auto] Failed to apply by itself; use the panel.", "[auto] Falha ao aplicar sozinho; use o painel.", "[auto] Error al aplicar solo; usa el panel.", "[auto] Échec de l'application automatique ; utilisez le panneau.", "[auto] Selbstständiges Anwenden fehlgeschlagen; nutze das Panel."),
 ("L_AUTO_NO_TARGETS", "[auto] Game has no hookable targets; auto-apply skipped for this game.", "[auto] Jogo sem alvos hookáveis; automático ignorado neste jogo.", "[auto] Juego sin objetivos enganchables; automático omitido en este juego.", "[auto] Jeu sans cible interceptable ; auto ignoré pour ce jeu.", "[auto] Spiel ohne hookbare Ziele; Automatik für dieses Spiel übersprungen."),
 ("L_GAME_NO_LIB", "[game] libScePad unavailable (pid %d).", "[jogo] libScePad indisponível (pid %d).", "[juego] libScePad no disponible (pid %d).", "[jeu] libScePad indisponible (pid %d).", "[Spiel] libScePad nicht verfügbar (PID %d)."),
 ("L_GAME_NO_BASE", "[game] libScePad base unavailable.", "[jogo] Base da libScePad indisponível.", "[juego] Base de libScePad no disponible.", "[jeu] Base de libScePad indisponible.", "[Spiel] Basis von libScePad nicht verfügbar."),
 ("L_GAME_HEADER", "[game] --- targets (inline hook in the game) ---", "[jogo] --- alvos (inline hook no jogo) ---", "[juego] --- objetivos (inline hook en el juego) ---", "[jeu] --- cibles (inline hook dans le jeu) ---", "[Spiel] --- Ziele (Inline-Hook im Spiel) ---"),
 ("L_GAME_PID", "[game] pid %d, libScePad at 0x%lx", "[jogo] pid %d, libScePad em 0x%lx", "[juego] pid %d, libScePad en 0x%lx", "[jeu] pid %d, libScePad à 0x%lx", "[Spiel] PID %d, libScePad bei 0x%lx"),
 ("L_GAME_NOT_THUNK", "[game] %s is not a thunk (%02x %02x %02x %02x); skipped.", "[jogo] %s não é thunk (%02x %02x %02x %02x); pulado.", "[juego] %s no es un thunk (%02x %02x %02x %02x); omitido.", "[jeu] %s n'est pas un thunk (%02x %02x %02x %02x) ; ignoré.", "[Spiel] %s ist kein Thunk (%02x %02x %02x %02x); übersprungen."),
 ("L_GAME_UNKNOWN_STUB", "[game] %s points to an unknown stub; skipped.", "[jogo] %s aponta para stub desconhecido; pulado.", "[juego] %s apunta a un stub desconocido; omitido.", "[jeu] %s pointe vers un stub inconnu ; ignoré.", "[Spiel] %s zeigt auf einen unbekannten Stub; übersprungen."),
 ("L_GAME_RECOVERED", "[game] %s was already hooked (previous instance); recovered.", "[jogo] %s já estava enganchado (instância anterior); recuperado.", "[juego] %s ya estaba enganchado (instancia anterior); recuperado.", "[jeu] %s était déjà intercepté (instance précédente) ; récupéré.", "[Spiel] %s war bereits gehookt (vorherige Instanz); wiederhergestellt."),
 ("L_GAME_THUNK", "[game] %s: thunk 0x%lx jmp@%d -> internal 0x%lx (mode %d)", "[jogo] %s: thunk 0x%lx jmp@%d -> interno 0x%lx (modo %d)", "[juego] %s: thunk 0x%lx jmp@%d -> interno 0x%lx (modo %d)", "[jeu] %s : thunk 0x%lx jmp@%d -> interne 0x%lx (mode %d)", "[Spiel] %s: Thunk 0x%lx jmp@%d -> intern 0x%lx (Modus %d)"),
 ("L_GAME_NO_MAP", "[game] Memory map unavailable.", "[jogo] Mapa de memória indisponível.", "[juego] Mapa de memoria no disponible.", "[jeu] Carte mémoire indisponible.", "[Spiel] Speicherkarte nicht verfügbar."),
 ("L_GAME_READY", "[game] Ready to apply: %d functions, cave 0x%lx (%lu bytes).", "[jogo] Pronto para aplicar: %d funções, cave 0x%lx (%lu bytes).", "[juego] Listo para aplicar: %d funciones, cave 0x%lx (%lu bytes).", "[jeu] Prêt à appliquer : %d fonctions, cave 0x%lx (%lu octets).", "[Spiel] Bereit zum Anwenden: %d Funktionen, Cave 0x%lx (%lu Bytes)."),
 ("L_GAME_NOT_READY", "[game] Not applicable (%d functions, cave %lu bytes).", "[jogo] Não aplicável (%d funções, cave %lu bytes).", "[juego] No aplicable (%d funciones, cave %lu bytes).", "[jeu] Non applicable (%d fonctions, cave %lu octets).", "[Spiel] Nicht anwendbar (%d Funktionen, Cave %lu Bytes)."),
 ("L_GAME_CLOSED", "[game] Closed (pid %d).", "[jogo] Encerrado (pid %d).", "[juego] Cerrado (pid %d).", "[jeu] Fermé (pid %d).", "[Spiel] Beendet (PID %d)."),
]

spec = re.compile(r'%(?:%|[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?[diouxXsc])')
def specs(f): return [x for x in spec.findall(f) if x != '%%']
bad = 0
for table in (NOTIFY, LOGS):
    ids = [r[0] for r in table]; assert len(ids) == len(set(ids)), "id duplicado"
    for row in table:
        assert len(row) == 6, row[0]
        base = specs(row[1])
        for lang, f in zip(LANGS[1:], row[2:]):
            if specs(f) != base:
                print("ARGS DIFERENTES", row[0], lang, base, specs(f)); bad += 1
if bad: sys.exit(1)

def cstr(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
out = ['/* SPDX-License-Identifier: GPL-3.0-or-later */',
       '/* Generated by gen_i18n.py. Edit the generator to make changes. Languages: ' + ', '.join(LANGS) + ' */',
       '#ifndef DUALSENSE_I18N_H', '#define DUALSENSE_I18N_H', '',
       'enum { ' + ', '.join('LANG_' + l.upper() for l in LANGS) + ', LANG_COUNT };',
       '#ifdef DUALSENSE_I18N_IMPLEMENTATION',
       'const char *const lang_codes[LANG_COUNT] = { ' + ', '.join(cstr(l) for l in LANGS) + ' };',
       '#else', 'extern const char *const lang_codes[LANG_COUNT];', '#endif', '',
       'int language_from_code(const char *code);', '']
for name, table, cnt in (("messages", NOTIFY, "MSG_COUNT"), ("log_formats", LOGS, "L_COUNT")):
    out.append('enum {')
    for row in table: out.append('    ' + row[0] + ',')
    out.append('    ' + cnt + '\n};')
    out.append('#ifdef DUALSENSE_I18N_IMPLEMENTATION')
    out.append('static const char *const %s[%s][LANG_COUNT] = {' % (name, cnt))
    for row in table:
        out.append('    [%s] = {' % row[0])
        out.append(',\n'.join('        ' + cstr(f) for f in row[1:]))
        out.append('    },')
    out.append('};\n#endif\n')
out.append('#endif')
open(sys.argv[1], 'w', encoding='utf-8').write('\n'.join(out) + '\n')
print("ok:", len(NOTIFY), "notificacoes,", len(LOGS), "logs, max len", max(len(f.encode()) for r in LOGS for f in r[1:]))
