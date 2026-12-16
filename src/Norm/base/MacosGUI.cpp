// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

#define UIDEV
#include "MacosGUI.h"

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <atomic>
#include <pthread.h>
#include <thread>
#include <unistd.h>

// Les fonctions de ce namespace anonyme encapsulent les appels a l'API Objective-C depuis ce fichier C++.
namespace
{
// Indicateur partage entre le thread principal et le thread secondaire
// Indique si la boucle d'evenements GUI est en cours d'execution
// Le type atomique evite une course de donnees lors des lectures et ecritures concurrentes.
std::atomic<bool> bGUIEventLoopRunning(false);

// Reference au delegue AppKit qui redirige la fermeture vers l'interface Java.
id applicationTerminationDelegate = nil;

// Transmettre la demande de fermeture a l'interface Java sans terminer directement le processus.
void MacosRequestApplicationQuit(id self, SEL selector, id sender)
{
	JNIEnv* env;
	jclass guiUnitClass;
	jmethodID quitMethod;

	(void)self;
	(void)selector;
	(void)sender;
	env = UIObject::GraphicGetJNIEnv();
	if (env == NULL)
		return;
	guiUnitClass = UIObject::GraphicGetGUIUnitID();
	if (guiUnitClass == NULL)
		return;
	quitMethod = UIObject::GraphicGetStaticMethodID(guiUnitClass, "GUIUnit", "macRequestApplicationQuit", "()V");
	if (quitMethod != NULL)
	{
		env->CallStaticVoidMethod(guiUnitClass, quitMethod);
		if (env->ExceptionCheck())
		{
			UIObject::DisplayJavaException(env);
			Global::AddError("Java", "GUIUnit", "Unable to request application quit");
		}
	}
	env->DeleteLocalRef(guiUnitClass);
}

// Intercepter la demande de terminaison AppKit et laisser Java fermer ses fenetres normalement.
long MacosHandleApplicationShouldTerminate(id self, SEL selector, id sender)
{
	MacosRequestApplicationQuit(self, selector, sender);

	// NSTerminateCancel maintient la boucle AppKit active pendant la fermeture Java.
	return 0;
}

// Appeler une methode Objective-C sans argument et recuperer son resultat.
id MacosSendObjectMessage(id receiver, const char* sSelectorName)
{
	return ((id (*)(id, SEL))objc_msgSend)(receiver, sel_registerName(sSelectorName));
}

// Appeler une methode Objective-C avec un objet et recuperer son resultat.
id MacosSendObjectMessageWithObject(id receiver, const char* sSelectorName, id argument)
{
	return ((id (*)(id, SEL, id))objc_msgSend)(receiver, sel_registerName(sSelectorName), argument);
}

// Appeler une methode Objective-C sans argument et recuperer son resultat booleen.
BOOL MacosSendBooleanMessage(id receiver, const char* sSelectorName)
{
	return ((BOOL (*)(id, SEL))objc_msgSend)(receiver, sel_registerName(sSelectorName));
}

// Verifier si un objet repond a une methode Objective-C.
BOOL MacosRespondsToSelector(id receiver, const char* sSelectorName)
{
	return ((BOOL (*)(id, SEL, SEL))objc_msgSend)(receiver, sel_registerName("respondsToSelector:"),
						      sel_registerName(sSelectorName));
}

// Appeler une methode Objective-C sans argument et sans resultat.
void MacosSendVoidMessage(id receiver, const char* sSelectorName)
{
	((void (*)(id, SEL))objc_msgSend)(receiver, sel_registerName(sSelectorName));
}

// Appeler une methode Objective-C avec un objet et sans resultat.
void MacosSendVoidMessageWithObject(id receiver, const char* sSelectorName, id argument)
{
	((void (*)(id, SEL, id))objc_msgSend)(receiver, sel_registerName(sSelectorName), argument);
}

// Appeler une methode Objective-C avec un entier long et sans resultat.
void MacosSendVoidMessageWithLong(id receiver, const char* sSelectorName, long lArgument)
{
	((void (*)(id, SEL, long))objc_msgSend)(receiver, sel_registerName(sSelectorName), lArgument);
}

// Appeler une methode Objective-C avec un booleen et sans resultat.
void MacosSendVoidMessageWithBoolean(id receiver, const char* sSelectorName, BOOL bArgument)
{
	((void (*)(id, SEL, BOOL))objc_msgSend)(receiver, sel_registerName(sSelectorName), bArgument);
}

// Creer une sous-classe du delegue courant sans modifier ses autres callbacks AWT.
Class MacosGetApplicationTerminationDelegateClass(Class superClass)
{
	Class delegateClass;
	SEL terminateSelector;

	if (superClass == Nil)
	{
		Global::AddError("GUI", "macOS", "Unable to find application delegate superclass");
		return Nil;
	}

	// Reutiliser une classe deja creee ou preparer une sous-classe du delegue courant.
	delegateClass = objc_getClass("KhiopsApplicationTerminationDelegate");
	if (delegateClass == Nil)
	{
		delegateClass = objc_allocateClassPair(superClass, "KhiopsApplicationTerminationDelegate", 0);
		if (delegateClass == Nil)
		{
			Global::AddError("GUI", "macOS", "Unable to create application termination delegate");
			return Nil;
		}

		terminateSelector = sel_registerName("applicationShouldTerminate:");
		if (not class_addMethod(delegateClass, terminateSelector, (IMP)MacosHandleApplicationShouldTerminate,
					"q@:@"))
		{
			objc_disposeClassPair(delegateClass);
			Global::AddError("GUI", "macOS", "Unable to add application termination handler");
			return Nil;
		}
		objc_registerClassPair(delegateClass);
	}
	else if (class_getSuperclass(delegateClass) != superClass)
	{
		Global::AddError("GUI", "macOS", "Unexpected application termination delegate class");
		return Nil;
	}
	return delegateClass;
}

// Installer l'interception apres que AWT a installe son delegue et affiche une fenetre.
void MacosInstallApplicationTerminationHandler(id nsApp)
{
	id originalDelegate;
	Class originalDelegateClass;
	Class delegateClass;
	Class previousDelegateClass;

	if (nsApp == nil or applicationTerminationDelegate != nil)
		return;

	// Recuperer le delegue courant pour conserver les callbacks AWT existants.
	originalDelegate = MacosSendObjectMessage(nsApp, "delegate");
	if (originalDelegate == nil)
		originalDelegateClass = (Class)objc_getClass("NSObject");
	else
		originalDelegateClass = object_getClass(originalDelegate);
	delegateClass = MacosGetApplicationTerminationDelegateClass(originalDelegateClass);
	if (delegateClass == Nil)
		return;

	// Etendre le delegue AWT ou creer un delegue minimal si aucun n'est defini.
	if (originalDelegate == nil)
	{
		applicationTerminationDelegate =
		    MacosSendObjectMessage(MacosSendObjectMessage((id)delegateClass, "alloc"), "init");
		if (applicationTerminationDelegate == nil)
		{
			Global::AddError("GUI", "macOS", "Unable to instantiate application termination delegate");
			return;
		}
	}
	else
	{
		previousDelegateClass = object_setClass(originalDelegate, delegateClass);
		if (previousDelegateClass != originalDelegateClass)
		{
			Global::AddError("GUI", "macOS", "Unable to extend application delegate");
			return;
		}
		applicationTerminationDelegate = MacosSendObjectMessage(originalDelegate, "retain");
	}

	// Installer le delegue qui intercepte uniquement la demande de terminaison.
	MacosSendVoidMessageWithObject(nsApp, "setDelegate:", applicationTerminationDelegate);
}

// Enregistrer un observateur de notification pour toutes les instances.
id MacosAddNotificationObserver(id notificationCenter, id notificationName, void (^notificationHandler)(id))
{
	return ((id (*)(id, SEL, id, id, id, void (^)(id)))objc_msgSend)(
	    notificationCenter, sel_registerName("addObserverForName:object:queue:usingBlock:"), notificationName, nil,
	    nil, notificationHandler);
}

// Creer une chaine NSString a partir d'une chaine UTF-8.
id MacosCreateString(const char* sValue)
{
	return ((id (*)(id, SEL, const char*))objc_msgSend)((id)objc_getClass("NSString"),
							    sel_registerName("stringWithUTF8String:"), sValue);
}

// Creer le nom d'une application a partir d'un prefixe et du nom du bundle.
id MacosCreateApplicationMenuTitle(const char* sPrefix, id applicationName)
{
	return MacosSendObjectMessageWithObject(MacosCreateString(sPrefix),
						"stringByAppendingString:", applicationName);
}

// Ajouter une commande au menu en configurant sa cible et son raccourci optionnel.
void MacosAddMenuItem(id menu, id title, const char* sAction, id keyEquivalent, id target, unsigned long lModifierMask)
{
	id menuItem;

	menuItem = ((id (*)(id, SEL, id, SEL, id))objc_msgSend)(
	    menu, sel_registerName("addItemWithTitle:action:keyEquivalent:"), title, sel_registerName(sAction),
	    keyEquivalent);
	if (target != nil)
		((void (*)(id, SEL, id))objc_msgSend)(menuItem, sel_registerName("setTarget:"), target);
	if (lModifierMask != 0)
		((void (*)(id, SEL, unsigned long))objc_msgSend)(
		    menuItem, sel_registerName("setKeyEquivalentModifierMask:"), lModifierMask);
}

// Ajouter un separateur au menu.
void MacosAddMenuSeparator(id menu)
{
	id separator;

	separator = MacosSendObjectMessage((id)objc_getClass("NSMenuItem"), "separatorItem");
	((void (*)(id, SEL, id))objc_msgSend)(menu, sel_registerName("addItem:"), separator);
}

// Recuperer le nom affiche de l'application avec des replis pour les executables lances depuis Resources.
id MacosGetApplicationName()
{
	id bundle;
	id nameKey;
	id applicationName;
	id runningApplication;
	id processInfo;

	bundle = MacosSendObjectMessage((id)objc_getClass("NSBundle"), "mainBundle");
	nameKey = MacosCreateString("CFBundleName");
	applicationName = MacosSendObjectMessageWithObject(bundle, "objectForInfoDictionaryKey:", nameKey);
	if (applicationName == nil)
	{
		// L'executable peut etre situe dans Resources plutot que dans Contents/MacOS.
		runningApplication =
		    MacosSendObjectMessage((id)objc_getClass("NSRunningApplication"), "currentApplication");
		applicationName = MacosSendObjectMessage(runningApplication, "localizedName");
	}
	if (applicationName == nil)
	{
		processInfo = MacosSendObjectMessage((id)objc_getClass("NSProcessInfo"), "processInfo");
		applicationName = MacosSendObjectMessage(processInfo, "processName");
	}
	return applicationName;
}

// Creer la cible Objective-C qui transmet la commande Quit a l'interface Java.
Class MacosGetApplicationMenuTargetClass()
{
	Class targetClass;

	targetClass = objc_getClass("KhiopsApplicationMenuTarget");
	if (targetClass == Nil)
	{
		targetClass =
		    objc_allocateClassPair((Class)objc_getClass("NSObject"), "KhiopsApplicationMenuTarget", 0);
		if (targetClass == Nil or
		    not class_addMethod(object_getClass((id)targetClass), sel_registerName("requestApplicationQuit:"),
					(IMP)MacosRequestApplicationQuit, "v@:@"))
		{
			if (targetClass != Nil)
				objc_disposeClassPair(targetClass);
			Global::AddError("GUI", "macOS", "Unable to create application menu target");
			return Nil;
		}
		objc_registerClassPair(targetClass);
	}
	return targetClass;
}

// Ajouter les actions standard du menu application avec leurs raccourcis.
// Masquer : Cmd+H, Masquer les autres : Option+Cmd+H, Afficher tout : aucun, Quitter : Cmd+Q.
void MacosPopulateApplicationMenu(id appMenu)
{
	id applicationName;
	id target;
	id hideKey;
	id emptyKey;
	unsigned long lHideOthersModifierMask;

	target = (id)MacosGetApplicationMenuTargetClass();
	if (target == nil)
		return;

	applicationName = MacosGetApplicationName();
	hideKey = MacosCreateString("h");
	emptyKey = MacosCreateString("");
	lHideOthersModifierMask = (1UL << 20) | (1UL << 19);

	// Les cibles nil utilisent la chaine des repondeurs AppKit pour les actions systeme.
	MacosAddMenuItem(appMenu, MacosCreateApplicationMenuTitle("Hide ", applicationName), "hide:", hideKey, nil, 0);
	MacosAddMenuItem(appMenu, MacosCreateString("Hide Others"), "hideOtherApplications:", hideKey, nil,
			 lHideOthersModifierMask);
	MacosAddMenuItem(appMenu, MacosCreateString("Show All"), "unhideAllApplications:", emptyKey, nil, 0);
	MacosAddMenuSeparator(appMenu);
	MacosAddMenuItem(appMenu, MacosCreateApplicationMenuTitle("Quit ", applicationName),
			 "requestApplicationQuit:", MacosCreateString("q"), target, 0);
}

// Activer l'application et sa fenetre sur la file principale apres la mise a jour AppKit.
void MacosActivateWindow(void* context)
{
	id window = (id)context;

	// Ne pas rouvrir une fenetre fermee depuis la reception de la notification.
	if (MacosSendBooleanMessage(window, "isVisible"))
	{
		id nsApp = MacosSendObjectMessage((id)objc_getClass("NSApplication"), "sharedApplication");
		MacosSendVoidMessageWithLong(nsApp, "setActivationPolicy:", 0L);

		// Preferer l'API macOS 14+, avec repli pour les versions anterieures.
		if (MacosRespondsToSelector(nsApp, "activate"))
			MacosSendVoidMessage(nsApp, "activate");
		else
			MacosSendVoidMessageWithBoolean(nsApp, "activateIgnoringOtherApps:", (BOOL)1);

		// L'activation de l'application ne garantit pas le focus clavier de sa fenetre.
		MacosSendVoidMessageWithObject(window, "makeKeyAndOrderFront:", nil);
	}

	// Liberer la reference conservee avant la planification de cet appel.
	MacosSendVoidMessage(window, "release");
}

// AWT peut activer le menu d'une ancienne fenetre apres un changement de focus.
void MacosRefreshActiveWindowMenu(void* context)
{
	(void)context;
	id nsApp = MacosSendObjectMessage((id)objc_getClass("NSApplication"), "sharedApplication");
	if (not MacosSendBooleanMessage(nsApp, "isActive"))
		return;

	id window = MacosSendObjectMessage(nsApp, "keyWindow");
	id delegate = MacosSendObjectMessage(window, "delegate");
	Class awtWindowClass = objc_getClass("AWTWindow");
	if (awtWindowClass == Nil or
	    not((BOOL (*)(id, SEL, Class))objc_msgSend)(delegate, sel_registerName("isKindOfClass:"), awtWindowClass))
		return;

	if (not MacosRespondsToSelector(delegate, "javaMenuBar") or
	    not MacosRespondsToSelector(delegate, "activateWindowMenuBar"))
	{
		static bool warned = false;
		if (not warned)
		{
			fprintf(stderr, "Unable to restore the macOS window menu: unsupported AWT window delegate\n");
			warned = true;
		}
		return;
	}
	if (MacosSendObjectMessage(delegate, "javaMenuBar") != nil)
		MacosSendVoidMessage(delegate, "activateWindowMenuBar");
}

// Reaffecter le menu principal apres la fermeture d'une fenetre pour qu'AppKit le redessine.
void MacosRefreshMenuBar(void* context)
{
	(void)context;
	id nsApp = MacosSendObjectMessage((id)objc_getClass("NSApplication"), "sharedApplication");
	id mainMenu = MacosSendObjectMessage(nsApp, "mainMenu");
	if (mainMenu != nil)
	{
		MacosSendObjectMessage(mainMenu, "retain");
		MacosSendVoidMessageWithObject(nsApp, "setMainMenu:", nil);
		MacosSendVoidMessageWithObject(nsApp, "setMainMenu:", mainMenu);
		MacosSendVoidMessage(mainMenu, "release");
	}
	MacosRefreshActiveWindowMenu(NULL);
}
} // namespace
#endif

boolean MacosIsGUIEventLoopRunning()
{
#ifdef __APPLE__
	return bGUIEventLoopRunning.load();
#else
	return false;
#endif
}

void MacosRunGUI(MacosGUIThreadFunction function, void* context)
{
#ifdef __APPLE__
	// Sur macOS, le thread principal doit traiter les evenements AppKit via [NSApp run]
	// pendant que la fonction est executee sur un thread secondaire.
	if (pthread_main_np())
	{
		// Installer UITaskProgression maintenant que AppKit va demarrer
		if (TaskProgression::GetManager() == NULL and not TaskProgression::IsStarted())
			TaskProgression::SetManager(UITaskProgression::GetManager());

		id notificationCenter =
		    MacosSendObjectMessage((id)objc_getClass("NSNotificationCenter"), "defaultCenter");
		__block id activationObserver = nil;
		id closeMenuObserver = nil;
		id keyMenuObserver = nil;
		id nsApp = MacosSendObjectMessage((id)objc_getClass("NSApplication"), "sharedApplication");
		if (nsApp)
		{
			// Forcer l'apparence Aqua pour un theme Light
			id appearanceName = MacosCreateString("NSAppearanceNameAqua");
			id aquaAppearance = MacosSendObjectMessageWithObject((id)objc_getClass("NSAppearance"),
									     "appearanceNamed:", appearanceName);
			if (aquaAppearance)
				MacosSendVoidMessageWithObject(nsApp, "setAppearance:", aquaAppearance);

			// NSApplicationActivationPolicyRegular = 0: icone Dock, focus normal
			MacosSendVoidMessageWithLong(nsApp, "setActivationPolicy:", 0L);

			// Menu principal avec un menu application: AWT y insere les menus Java des fenetres
			if (MacosSendObjectMessage(nsApp, "mainMenu") == nil)
			{
				id mainMenu = MacosSendObjectMessage(
				    MacosSendObjectMessage((id)objc_getClass("NSMenu"), "alloc"), "init");
				id appMenu = MacosSendObjectMessage(
				    MacosSendObjectMessage((id)objc_getClass("NSMenu"), "alloc"), "init");
				id appMenuItem = MacosSendObjectMessage(
				    MacosSendObjectMessage((id)objc_getClass("NSMenuItem"), "alloc"), "init");
				MacosSendVoidMessageWithObject(appMenuItem, "setSubmenu:", appMenu);
				MacosSendVoidMessageWithObject(mainMenu, "addItem:", appMenuItem);
				MacosPopulateApplicationMenu(appMenu);
				MacosSendVoidMessageWithObject(nsApp, "setMainMenu:", mainMenu);
				MacosSendVoidMessage(appMenuItem, "release");
				MacosSendVoidMessage(appMenu, "release");
				MacosSendVoidMessage(mainMenu, "release");
			}

			// L'initialisation AWT peut annuler l'activation demandee au lancement.
			// Attendre une fenetre visible plutot que sa prise de focus, qui peut justement ne jamais arriver.
			id notificationName = MacosCreateString("NSWindowDidUpdateNotification");
			activationObserver =
			    MacosAddNotificationObserver(notificationCenter, notificationName, ^(id notification) {
			      id window = MacosSendObjectMessage(notification, "object");
			      if (not MacosSendBooleanMessage(window, "isVisible"))
				      return;

			      // Intercepter les demandes de fermeture du Dock avant la sortie de la boucle AppKit.
			      MacosInstallApplicationTerminationHandler(nsApp);

			      // Activation unique: les rafraichissements suivants ne doivent pas reprendre le focus.
			      MacosSendVoidMessageWithObject(notificationCenter, "removeObserver:", activationObserver);
			      activationObserver = nil;

			      // Conserver la fenetre jusqu'a l'appel differe, qui la liberera.
			      MacosSendObjectMessage(window, "retain");

			      // Laisser AppKit terminer la mise a jour en cours avant de demander l'activation.
			      dispatch_async_f(dispatch_get_main_queue(), window, MacosActivateWindow);
			    });

			// Rafraichir le menu apres la fermeture ou le changement de fenetre active.
			closeMenuObserver = MacosAddNotificationObserver(
			    notificationCenter, MacosCreateString("NSWindowWillCloseNotification"), ^(id notification) {
			      (void)notification;
			      dispatch_async_f(dispatch_get_main_queue(), NULL, MacosRefreshMenuBar);
			    });
			keyMenuObserver = MacosAddNotificationObserver(
			    notificationCenter, MacosCreateString("NSWindowDidBecomeKeyNotification"),
			    ^(id notification) {
			      (void)notification;
			      dispatch_async_f(dispatch_get_main_queue(), NULL, MacosRefreshActiveWindowMenu);
			    });
		}

		// La fonction est executee sur le thread secondaire pour laisser le thread principal
		// traiter les evenements AppKit; a sa fin, on demande a NSApp de sortir de sa boucle.
		std::thread jniThread(
		    [function, context, nsApp]()
		    {
			    function(context);
			    if (nsApp)
				    dispatch_async(dispatch_get_main_queue(), ^{
				      MacosSendVoidMessageWithObject(nsApp, "stop:", nil);
				    });
		    });

		if (nsApp)
		{
			// Completer la sequence de lancement pour que l'activation soit reconnue par macOS
			MacosSendVoidMessage(nsApp, "finishLaunching");
			MacosSendVoidMessageWithBoolean(nsApp, "activateIgnoringOtherApps:", (BOOL)1);
			bGUIEventLoopRunning.store(true);
			MacosSendVoidMessage(nsApp, "run");
			bGUIEventLoopRunning.store(false);
		}

		// Retirer l'observateur si la boucle se termine avant le premier affichage.
		if (activationObserver != nil)
			MacosSendVoidMessageWithObject(notificationCenter, "removeObserver:", activationObserver);
		if (closeMenuObserver != nil)
			MacosSendVoidMessageWithObject(notificationCenter, "removeObserver:", closeMenuObserver);
		if (keyMenuObserver != nil)
			MacosSendVoidMessageWithObject(notificationCenter, "removeObserver:", keyMenuObserver);
		jniThread.join();
	}
	else
	{
		function(context);
	}
#endif
}

namespace
{
struct MacosGUIUnitContext
{
	JavaVM* jvm;
	jobject guiObject;
	jmethodID method;
};

void MacosCallGUIUnit(void* context)
{
	MacosGUIUnitContext* guiUnitContext = (MacosGUIUnitContext*)context;
	JNIEnv* env = NULL;
	guiUnitContext->jvm->AttachCurrentThread((void**)&env, NULL);
	env->CallVoidMethod(guiUnitContext->guiObject, guiUnitContext->method);
	env->DeleteGlobalRef(guiUnitContext->guiObject);
	guiUnitContext->jvm->DetachCurrentThread();
}
} // namespace

void MacosOpenGUIUnit(JNIEnv* env, jobject guiObject, jmethodID mid)
{
#ifdef __APPLE__
	if (pthread_main_np())
	{
		JavaVM* jvm = NULL;
		env->GetJavaVM(&jvm);
		assert(jvm != NULL);
		MacosGUIUnitContext context;
		context.jvm = jvm;
		context.guiObject = env->NewGlobalRef(guiObject);
		context.method = mid;
		MacosRunGUI(MacosCallGUIUnit, &context);
	}
	else
		env->CallVoidMethod(guiObject, mid);
#else
	env->CallVoidMethod(guiObject, mid);
#endif
}

void MacosSetJavaStartedOnFirstThread()
{
#ifdef __APPLE__
	char sEnvVarName[64];
	snprintf(sEnvVarName, sizeof(sEnvVarName), "JAVA_STARTED_ON_FIRST_THREAD_%d", (int)getpid());
	setenv(sEnvVarName, "1", 1);
#endif
}
