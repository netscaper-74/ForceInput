// ForceInput - everything the menu says: English, French, Spanish.
#pragma once

#define FI_TEXTS(X) \
  /* main page */ \
  X(AUTO, L"Automatic", L"Automatique", L"Automático") \
  X(PAD, L"Controller only", L"Manette seulement", L"Solo mando") \
  X(KBM, L"Keyboard and mouse only", L"Clavier et souris seulement", L"Solo teclado y ratón") \
  X(AUTO_H, L"The game follows the last device you touched.", L"Le jeu suit le dernier appareil utilisé.", L"El juego sigue el último dispositivo usado.") \
  X(PAD_H, L"The keyboard and the mouse do nothing in the game.", L"Le clavier et la souris ne font plus rien dans le jeu.", L"El teclado y el ratón no hacen nada en el juego.") \
  X(KBM_H, L"The controller stays connected but does nothing in the game.", L"La manette reste branchée mais ne fait plus rien dans le jeu.", L"El mando sigue conectado pero no hace nada en el juego.") \
  X(PRESETS, L"Presets", L"Presets", L"Presets") \
  X(PRESETS_H, L"Save, load, share your settings.", L"Enregistrer, charger, partager tes réglages.", L"Guardar, cargar y compartir tus ajustes.") \
  X(CONTROLLER, L"Controller", L"Manette", L"Mando") \
  X(CONTROLLER_H, L"Detect it again, dead zones, unplugging.", L"La redétecter, zones mortes, débranchement.", L"Volver a detectarlo, zonas muertas, desconexión.") \
  X(OPTIONS, L"Options", L"Options", L"Opciones") \
  X(OPTIONS_H, L"Cursor, shortcuts, notifications, menu key, language.", L"Curseur, raccourcis, notifications, touche du menu, langue.", L"Cursor, atajos, notificaciones, tecla del menú, idioma.") \
  X(RESET, L"Reset everything to default", L"Tout remettre par défaut", L"Restablecer todo") \
  X(RESET_H, L"Your presets are kept.", L"Tes presets sont gardés.", L"Tus presets se conservan.") \
  X(RESET_DONE, L"Everything is back to default.", L"Tout est remis par défaut.", L"Todo restablecido.") \
  X(CLOSE, L"Close", L"Fermer", L"Cerrar") \
  X(CLOSE_H, L"Back to the game.", L"Retour au jeu.", L"Volver al juego.") \
  X(CONFIRM, L"Enter again to confirm", L"Entrée encore pour confirmer", L"Intro otra vez para confirmar") \
  /* presets */ \
  X(NEW, L"Save current settings...", L"Enregistrer les réglages actuels...", L"Guardar los ajustes actuales...") \
  X(NEW_H, L"Creates a preset; you choose its name.", L"Crée un preset ; tu choisis son nom.", L"Crea un preset; tú eliges el nombre.") \
  X(IMPORT, L"Import...", L"Importer...", L"Importar...") \
  X(IMPORT_H, L"From a .forceinput file or a copied text.", L"Depuis un fichier .forceinput ou un texte copié.", L"Desde un archivo .forceinput o un texto copiado.") \
  X(OPEN_H, L"Enter: load, rename, export, delete.", L"Entrée : charger, renommer, exporter, supprimer.", L"Intro: cargar, renombrar, exportar, eliminar.") \
  X(IN_USE, L"in use", L"actif", L"en uso") \
  X(CHANGED, L"in use, changed", L"actif, modifié", L"en uso, modificado") \
  X(LOAD, L"Load", L"Charger", L"Cargar") \
  X(LOAD_H, L"Applies this preset now.", L"Applique ce preset maintenant.", L"Aplica este preset ahora.") \
  X(REPLACE, L"Replace with current settings", L"Remplacer par les réglages actuels", L"Reemplazar por los ajustes actuales") \
  X(REPLACE_H, L"Keeps the name, saves the settings of the moment.", L"Garde le nom, enregistre les réglages du moment.", L"Mantiene el nombre, guarda los ajustes del momento.") \
  X(RENAME, L"Rename...", L"Renommer...", L"Renombrar...") \
  X(RENAME_H, L"Gives it another name.", L"Lui donne un autre nom.", L"Le da otro nombre.") \
  X(COPY, L"Copy as text", L"Copier en texte", L"Copiar como texto") \
  X(COPY_H, L"To paste to a friend, on Discord for example.", L"À coller à un ami, sur Discord par exemple.", L"Para pegárselo a un amigo, en Discord por ejemplo.") \
  X(EXPORT, L"Export to the Desktop", L"Exporter sur le Bureau", L"Exportar al Escritorio") \
  X(EXPORT_H, L"As a .forceinput file.", L"Sous forme de fichier .forceinput.", L"Como archivo .forceinput.") \
  X(DELETE, L"Delete", L"Supprimer", L"Eliminar") \
  X(DELETE_H, L"For good: export it first if in doubt.", L"Définitif : exporte-le avant si tu hésites.", L"Definitivo: expórtalo antes si dudas.") \
  X(PASTE, L"Paste a copied preset", L"Coller un preset copié", L"Pegar un preset copiado") \
  X(PASTE_H, L"Text copied with \"Copy as text\".", L"Texte copié avec « Copier en texte ».", L"Texto copiado con \"Copiar como texto\".") \
  X(FILES_H, L"Import this file.", L"Importer ce fichier.", L"Importar este archivo.") \
  X(DOWNLOADS, L"Downloads", L"Téléchargements", L"Descargas") \
  X(DESKTOP, L"Desktop", L"Bureau", L"Escritorio") \
  X(NO_FILES, L"Put a .forceinput file in Downloads or on the Desktop.", L"Mets un fichier .forceinput dans Téléchargements ou sur le Bureau.", L"Pon un archivo .forceinput en Descargas o en el Escritorio.") \
  X(SAVED, L"Preset saved.", L"Preset enregistré.", L"Preset guardado.") \
  X(LOADED, L"Preset loaded", L"Preset chargé", L"Preset cargado") \
  X(RENAMED, L"Preset renamed.", L"Preset renommé.", L"Preset renombrado.") \
  X(DELETED, L"Preset deleted.", L"Preset supprimé.", L"Preset eliminado.") \
  X(COPIED, L"Copied. Paste it wherever you like.", L"Copié. Colle-le où tu veux.", L"Copiado. Pégalo donde quieras.") \
  X(EXPORTED, L"On the Desktop: %ls", L"Sur le Bureau : %ls", L"En el Escritorio: %ls") \
  X(IMPORTED, L"Preset imported. Enter to load it.", L"Preset importé. Entrée pour le charger.", L"Preset importado. Intro para cargarlo.") \
  X(BAD_PRESET, L"This is not a ForceInput preset.", L"Ce n'est pas un preset ForceInput.", L"Esto no es un preset de ForceInput.") \
  X(FAILED, L"That did not work. Details in ForceInput.log.", L"Ça n'a pas marché. Détails dans ForceInput.log.", L"No ha funcionado. Detalles en ForceInput.log.") \
  X(NAME, L"Preset name", L"Nom du preset", L"Nombre del preset") \
  X(NAME_KEYS, L"Type a name   Enter: confirm   Esc: cancel", L"Tape un nom   Entrée : valider   Échap : annuler", L"Escribe un nombre   Intro: aceptar   Esc: cancelar") \
  X(NAME_PAD, L"Controller: up/down letter, right add, left delete", L"Manette : haut/bas lettre, droite ajouter, gauche effacer", L"Mando: arriba/abajo letra, derecha añadir, izquierda borrar") \
  /* controller */ \
  X(REDETECT, L"Detect the controller again", L"Redétecter la manette", L"Volver a detectar el mando") \
  X(REDETECT_H, L"If it stopped answering. No need to restart the game.", L"Si elle ne répond plus. Pas besoin de relancer le jeu.", L"Si dejó de responder. Sin reiniciar el juego.") \
  X(SEARCHING, L"Searching...", L"Recherche...", L"Buscando...") \
  X(FOUND, L"%ls: detected.", L"%ls : détectée.", L"%ls: detectado.") \
  X(WINDOWS_ONLY, L"Windows sees it (%ls), the game not yet. Unplug it and plug it back in.", L"Windows la voit (%ls), pas encore le jeu. Débranche et rebranche-la.", L"Windows lo ve (%ls), el juego aún no. Desconéctalo y conéctalo.") \
  X(NOT_FOUND, L"No controller. Check the cable or Bluetooth.", L"Aucune manette. Vérifie le câble ou le Bluetooth.", L"Ningún mando. Revisa el cable o el Bluetooth.") \
  X(LOST, L"If it is unplugged", L"Si elle se débranche", L"Si se desconecta") \
  X(LOST_H, L"In controller mode. When it comes back, the mode is still there.", L"En mode manette. Quand elle revient, le mode est toujours là.", L"En modo mando. Cuando vuelve, el modo sigue igual.") \
  X(LOST_WAIT, L"Wait for it", L"L'attendre", L"Esperarlo") \
  X(LOST_KEYS, L"Allow the keyboard", L"Autoriser le clavier", L"Permitir el teclado") \
  X(DEAD_L, L"Left stick dead zone", L"Zone morte stick gauche", L"Zona muerta stick izquierdo") \
  X(DEAD_R, L"Right stick dead zone", L"Zone morte stick droit", L"Zona muerta stick derecho") \
  X(DEAD_H, L"Against drift. Pushed now: left %d %%, right %d %%", L"Contre le drift. Poussé là : gauche %d %%, droit %d %%", L"Contra el drift. Ahora: izquierdo %d %%, derecho %d %%") \
  X(PAD_KEYS, L"Open the menu with the controller", L"Ouvrir le menu à la manette", L"Abrir el menú con el mando") \
  X(PAD_KEYS_H, L"DualSense: mute button. Any controller: hold L3 + R3.", L"DualSense : bouton micro. Toutes : maintenir L3 + R3.", L"DualSense: botón de silencio. Todos: mantener L3 + R3.") \
  /* options */ \
  X(CURSOR, L"Hide the cursor in controller mode", L"Cacher le curseur en mode manette", L"Ocultar el cursor en modo mando") \
  X(CURSOR_H, L"The mouse cursor no longer shows up during play.", L"Le curseur de la souris n'apparaît plus en jouant.", L"El cursor del ratón ya no aparece al jugar.") \
  X(FKEYS, L"Allow F1-F12 in controller mode", L"Autoriser F1 à F12 en mode manette", L"Permitir F1-F12 en modo mando") \
  X(FKEYS_H, L"Launcher and mod shortcuts stay available.", L"Les raccourcis du launcher et des mods restent disponibles.", L"Los atajos del launcher y de los mods siguen disponibles.") \
  X(GUARD, L"Automatic: ignore mouse movement", L"Automatique : ignorer la souris qui bouge", L"Automático: ignorar el ratón que se mueve") \
  X(GUARD_H, L"While the controller is in use, moving the mouse does nothing.", L"Tant que la manette sert, bouger la souris ne fait rien.", L"Mientras usas el mando, mover el ratón no hace nada.") \
  X(REMEMBER, L"Keep the mode next time", L"Garder le mode la prochaine fois", L"Mantener el modo la próxima vez") \
  X(REMEMBER_H, L"If not, every session starts in Automatic.", L"Sinon, chaque partie démarre en Automatique.", L"Si no, cada sesión empieza en Automático.") \
  X(NOTIFY, L"Notifications", L"Notifications", L"Notificaciones") \
  X(NOTIFY_H, L"Mode changes, controller unplugged or back.", L"Changement de mode, manette débranchée ou revenue.", L"Cambios de modo, mando desconectado o de vuelta.") \
  X(PLACE, L"Where notifications show", L"Place des notifications", L"Posición de las notificaciones") \
  X(PLACE_H, L"Always at the top of the screen.", L"Toujours en haut de l'écran.", L"Siempre en la parte superior.") \
  X(PLACE_C, L"Center", L"Centre", L"Centro") \
  X(PLACE_L, L"Left", L"Gauche", L"Izquierda") \
  X(PLACE_R, L"Right", L"Droite", L"Derecha") \
  X(KEY, L"Menu key", L"Touche du menu", L"Tecla del menú") \
  X(KEY_H, L"Enter, then press the new key.", L"Entrée, puis appuie sur la nouvelle touche.", L"Intro y luego pulsa la nueva tecla.") \
  X(PRESS_KEY, L"Press a key...", L"Appuie sur une touche...", L"Pulsa una tecla...") \
  X(SIZE, L"Menu size", L"Taille du menu", L"Tamaño del menú") \
  X(SIZE_H, L"For big or distant screens.", L"Pour un grand écran, ou loin du canapé.", L"Para pantallas grandes o lejanas.") \
  X(SIZE_S, L"Small", L"Petite", L"Pequeño") \
  X(SIZE_M, L"Normal", L"Normale", L"Normal") \
  X(SIZE_B, L"Large", L"Grande", L"Grande") \
  X(LANG, L"Language", L"Langue", L"Idioma") \
  X(LANG_H, L"Automatic: the language of Windows.", L"Automatique : la langue de Windows.", L"Automático: el idioma de Windows.") \
  /* shared */ \
  X(YES, L"Yes", L"Oui", L"Sí") \
  X(NO, L"No", L"Non", L"No") \
  X(NO_PAD, L"No controller", L"Aucune manette", L"Sin mando") \
  X(HINT, L"Arrows: move   Enter: select   Esc: close   %ls: next mode", L"Flèches : bouger   Entrée : choisir   Échap : fermer   %ls : mode suivant", L"Flechas: mover   Intro: elegir   Esc: cerrar   %ls: modo siguiente") \
  X(HINT_SUB, L"Arrows: move and change   Enter: select   Esc: back", L"Flèches : bouger et changer   Entrée : choisir   Échap : retour", L"Flechas: mover y cambiar   Intro: elegir   Esc: atrás") \
  X(CHANGE_WITH, L"%ls to change", L"%ls pour changer", L"%ls para cambiar") \
  X(PAD_BACK, L"Controller reconnected", L"Manette reconnectée", L"Mando reconectado") \
  X(PAD_GONE, L"Controller disconnected", L"Manette débranchée", L"Mando desconectado") \
  X(MODE_KEPT, L"Mode: %ls", L"Mode : %ls", L"Modo: %ls")

namespace fi {
enum Text {
#define FI_ENUM(id, en, fr, es) T_##id,
    FI_TEXTS(FI_ENUM)
#undef FI_ENUM
    T_COUNT
};
const wchar_t* text(int language, int id);  // language: 0 en, 1 fr, 2 es
}  // namespace fi
