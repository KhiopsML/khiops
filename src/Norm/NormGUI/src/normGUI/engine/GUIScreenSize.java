// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

// Ce logiciel est distribue sous la licence BSD 3-Clause-clear, dont le texte est disponible
// a l'adresse https://spdx.org/licenses/BSD-3-Clause-Clear.html ou dans le fichier "LICENSE" pour plus de details.

package normGUI.engine;

import java.awt.Component;
import java.awt.Container;
import java.awt.Dimension;
import java.awt.FlowLayout;
import java.awt.Frame;
import java.awt.GraphicsConfiguration;
import java.awt.GridBagConstraints;
import java.awt.GridBagLayout;
import java.awt.Insets;
import java.awt.Rectangle;
import java.awt.Toolkit;
import java.awt.Window;
import java.awt.event.ComponentAdapter;
import java.awt.event.ComponentEvent;
import java.awt.event.WindowAdapter;
import java.awt.event.WindowEvent;
import java.io.IOException;
import java.io.InputStream;
import java.util.EnumMap;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;
import java.util.Properties;
import javax.swing.AbstractButton;
import javax.swing.BorderFactory;
import javax.swing.JButton;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.JRadioButton;
import javax.swing.JSpinner;
import javax.swing.JTabbedPane;
import javax.swing.RootPaneContainer;
import javax.swing.SwingUtilities;
import javax.swing.Timer;
import javax.swing.UIManager;
import javax.swing.border.CompoundBorder;
import javax.swing.text.JTextComponent;

/**
 * Applique les dimensions du theme a chaque fenetre, sans modifier les valeurs globales du Look and Feel.
 */
public final class GUIScreenSize
{
        private enum Size
        {
                LARGE,
                MEDIUM,
                SMALL
        }

        private static final String MANAGED_STYLE = "Norm.screenSize.style";
        private static final String SCREEN_BOUNDS = "Norm.screenSize.bounds";
        private static final String CURRENT_PROFILE = "Norm.screenSize.current";
        private static final String SPACING = "Norm.componentSpacing";
        private static final String TAB_TOP = "Norm.tabbedPanes.contentTop";

        // Memorise un profil par taille d'ecran pour ne lire chaque fichier de proprietes qu'une seule fois
        private static final Map<Size, Profile> PROFILES = new EnumMap<>(Size.class);

        private GUIScreenSize() {}

        /**
         * Retourne le profil correspondant a la taille d'ecran specifiee.
         * @param size La taille d'ecran pour laquelle obtenir le profil.
         * @return Le profil correspondant a la taille d'ecran specifiee.
         */
        private static Profile profileFor(Size size) { return PROFILES.computeIfAbsent(size, Profile::new); }

        /**
         * Indique si le theme actuel est FlatArcOrangeIJTheme.
         * @return true si le theme actuel est FlatArcOrangeIJTheme, false sinon.
         */
        private static boolean isArcOrange()
        {
                return UIManager.getLookAndFeel().getClass().getName().equals(
                  "com.formdev.flatlaf.intellijthemes.FlatArcOrangeIJTheme");
        }

        /**
         * Surveille les changements de taille et de position de la fenetre specifiee.
         * @param window La fenetre a surveiller.
         */
        public static void track(Window window)
        {
                if (!isArcOrange())
                        return;

                Timer timer = new Timer(200, e -> update(window));
                timer.setRepeats(false);
                window.addComponentListener(new ComponentAdapter() {
                        public void componentMoved(ComponentEvent e)
                        {
                                timer.restart();
                        }
                        public void componentResized(ComponentEvent e)
                        {
                                timer.restart();
                        }
                });
                window.addWindowListener(new WindowAdapter() {
                        public void windowClosed(WindowEvent e)
                        {
                                timer.stop();
                        }
                });
                SwingUtilities.invokeLater(() -> update(window));
        }

        /**
         * Met a jour la configuration de l'interface en fonction de la taille et de la position de la fenetre
         * specifiee.
         * @param window La fenetre a mettre a jour.
         */
        private static void update(Window window)
        {
                GraphicsConfiguration configuration = window.getGraphicsConfiguration();
                if (configuration == null || !(window instanceof RootPaneContainer))
                        return;

                // Ne rien faire si la fenetre est deja adaptee a cet ecran
                JComponent root = ((RootPaneContainer)window).getRootPane();
                Insets insets = Toolkit.getDefaultToolkit().getScreenInsets(configuration);
                Rectangle bounds = configuration.getBounds();
                Rectangle screen = new Rectangle(bounds.x + insets.left,
                                                 bounds.y + insets.top,
                                                 Math.max(1, bounds.width - insets.left - insets.right),
                                                 Math.max(1, bounds.height - insets.top - insets.bottom));
                if (screen.equals(root.getClientProperty(SCREEN_BOUNDS)))
                        return;
                root.putClientProperty(SCREEN_BOUNDS, screen);

                boolean maximized =
                  window instanceof Frame && (((Frame)window).getExtendedState() & Frame.MAXIMIZED_BOTH) != 0;
                Profile previous = (Profile)root.getClientProperty(CURRENT_PROFILE);
                Profile profile = profileFor(classify(bounds.getSize()));
                if (profile != previous) {
                        // Les composants ont d'abord ete construits avec le profil de l'ecran principal
                        apply(root, profile);
                        root.putClientProperty(CURRENT_PROFILE, profile);
                        root.revalidate();
                        root.repaint();
                        if (previous != null && !maximized) {
                                window.setPreferredSize(null);
                                window.pack();
                        }
                }

                // Maintient la fenetre dans la zone utilisable de son ecran
                if (!maximized) {
                        Rectangle current = window.getBounds();
                        int width = Math.max(1, Math.min(current.width, screen.width));
                        int height = Math.max(1, Math.min(current.height, screen.height));
                        int x = Math.max(screen.x, Math.min(current.x, screen.x + screen.width - width));
                        int y = Math.max(screen.y, Math.min(current.y, screen.y + screen.height - height));
                        Rectangle adjusted = new Rectangle(x, y, width, height);
                        if (!adjusted.equals(current))
                                window.setBounds(adjusted);
                }
        }

        /**
         * Classifie la taille d'ecran specifiee en tant que SMALL, MEDIUM ou LARGE.
         * @param size La taille d'ecran a classifier.
         * @return La classification de la taille d'ecran.
         */
        static Size classify(Dimension size)
        {
                // LARGE is at least 1920x1080 and MEDIUM is at least 1280x900.
                // Both width and height are required, so short screens (e.g. 1920x1050) do not become LARGE.
                if (size.width >= 1920 && size.height >= 1080)
                        return Size.LARGE;
                if (size.width >= 1280 && size.height >= 900)
                        return Size.MEDIUM;
                return Size.SMALL;
        }

        /**
         * Applique le profil specifie au composant donne.
         * @param component Le composant a mettre a jour.
         * @param profile Le profil actuel.
         */
        static void apply(Component component, Profile profile)
        {
                if (component instanceof JComponent) {
                        JComponent jc = (JComponent)component;
                        updateBorder(jc, profile);
                        if (jc instanceof JButton && Boolean.TRUE.equals(jc.getClientProperty("Norm.smallButton")))
                                ((JButton)jc).setMargin(profile.insets("Norm.smallButton.margin"));
                        if (jc instanceof JRadioButton)
                                ((JRadioButton)jc).setMargin(profile.insets("Norm.radioButton.margin"));
                        if (Boolean.TRUE.equals(jc.getClientProperty("Norm.card.actionButtons")) &&
                            jc.getLayout() instanceof FlowLayout) {
                                ((FlowLayout)jc.getLayout()).setVgap(profile.integer("Norm.card.actionButtons.vgap"));
                                // Invalide le conteneur pour forcer la mise a jour de la disposition des boutons
                                // d'action
                                jc.invalidate();
                        }
                        if (jc instanceof JTabbedPane && (jc.getClientProperty("FlatLaf.style") == null ||
                                                          Boolean.TRUE.equals(jc.getClientProperty(MANAGED_STYLE)))) {
                                Map<String, Object> style = new HashMap<>();
                                style.put("tabHeight", profile.integer("TabbedPane.tabHeight"));
                                jc.putClientProperty("FlatLaf.style", style);
                                jc.putClientProperty(MANAGED_STYLE, Boolean.TRUE);
                        }
                }

                // Ne pas modifier les sous-composants internes des widgets complexes.
                if (component instanceof Container && !(component instanceof JComboBox) &&
                    !(component instanceof JSpinner) && !(component instanceof JTextComponent) &&
                    !(component instanceof AbstractButton)) {
                        Container container = (Container)component;
                        updateGridInsets(container, profile);
                        for (Component child : container.getComponents())
                                apply(child, profile);
                }
        }

        /**
         * Met a jour les marges des composants enfants du conteneur en fonction du profil specifie.
         * @param container Le conteneur dont les marges des composants enfants doivent etre mises a jour.
         * @param profile Le profil actuel.
         */
        private static void updateGridInsets(Container container, Profile profile)
        {
                // Ne pas modifier les marges des conteneurs qui n'utilisent pas GridBagLayout ou qui ne sont pas des
                // JComponent.
                if (!(container.getLayout() instanceof GridBagLayout) || !(container instanceof JComponent))
                        return;

                // Ne pas modifier les marges des conteneurs qui ne sont pas des cartes, des onglets ou des centres
                // d'unite.
                JComponent managed = (JComponent)container;
                if (!Boolean.TRUE.equals(managed.getClientProperty("Norm.card.content")) &&
                    !Boolean.TRUE.equals(managed.getClientProperty("Norm.tabbedPanes.content")) &&
                    !Boolean.TRUE.equals(managed.getClientProperty("Norm.unit.center")))
                        return;

                // Met a jour les marges des composants enfants du conteneur
                GridBagLayout layout = (GridBagLayout)container.getLayout();
                int spacing = profile.integer(SPACING);
                for (Component child : container.getComponents()) {
                        GridBagConstraints c = layout.getConstraints(child);
                        if (child instanceof JComponent &&
                            Boolean.TRUE.equals(((JComponent)child).getClientProperty("Norm.tabbedPanes")))
                                c.insets.set(profile.integer(TAB_TOP), spacing, profile.integer(TAB_TOP), spacing);
                        else
                                c.insets.set(spacing, spacing, spacing, spacing);
                        layout.setConstraints(child, c);
                }
                // Invalide le conteneur pour forcer la mise a jour de la disposition des composants enfants
                container.invalidate();
        }

        /**
         * Met a jour la bordure du composant en fonction du profil specifie.
         * @param component Le composant dont la bordure doit etre mise a jour.
         * @param profile Le profil actuel.
         */
        private static void updateBorder(JComponent component, Profile profile)
        {
                boolean card = Boolean.TRUE.equals(component.getClientProperty("Norm.card.content"));
                boolean tabs = Boolean.TRUE.equals(component.getClientProperty("Norm.tabbedPanes.content"));
                boolean action = Boolean.TRUE.equals(component.getClientProperty("Norm.actionPanel"));
                if (!(card || tabs || action) || !(component.getBorder() instanceof CompoundBorder))
                        return;
                CompoundBorder old = (CompoundBorder)component.getBorder();
                if (card) {
                        Insets i = profile.insets("Norm.card.content.padding");
                        component.setBorder(BorderFactory.createCompoundBorder(
                          old.getOutsideBorder(), BorderFactory.createEmptyBorder(i.top, i.left, i.bottom, i.right)));
                } else if (tabs)
                        component.setBorder(BorderFactory.createCompoundBorder(
                          BorderFactory.createEmptyBorder(profile.integer(TAB_TOP), 0, 0, 0), old.getInsideBorder()));
                else {
                        Insets i = profile.insets("Norm.actionPanel.padding");
                        component.setBorder(BorderFactory.createCompoundBorder(
                          old.getOutsideBorder(), BorderFactory.createEmptyBorder(i.top, i.left, i.bottom, i.right)));
                }
        }

        /**
         * Represente un profil de configuration pour l'interface utilisateur, charge a partir d'un fichier de
         * proprietes. Ce profil contient les valeurs de marges et d'autres parametres d'interface pour une taille
         * d'ecran donnee.
         * @param size La taille de l'ecran pour laquelle le profil doit etre charge.
         */
        static final class Profile
        {
                private final Properties values = new Properties();

                Profile(Size size)
                {
                        String path = "/normGUI/themes/" + size.name().toLowerCase(Locale.ROOT) +
                                      "/FlatArcOrangeIJTheme.properties";
                        try (InputStream stream = GUIScreenSize.class.getResourceAsStream(path)) {
                                if (stream == null)
                                        throw new IllegalStateException("Ressource de theme absente: " + path);
                                values.load(stream);
                        } catch (IOException e) {
                                throw new IllegalStateException("Impossible de lire le theme: " + path, e);
                        }
                }

                private String value(String key)
                {
                        String value = values.getProperty(key);
                        if (value == null)
                                throw new IllegalStateException("Valeur de theme absente: " + key);
                        return value.trim();
                }

                int integer(String key) { return Integer.parseInt(value(key)); }

                Insets insets(String key)
                {
                        String[] parts = value(key).split(",");
                        if (parts.length != 4)
                                throw new IllegalStateException("Marges de theme invalides: " + key);
                        return new Insets(Integer.parseInt(parts[0].trim()),
                                          Integer.parseInt(parts[1].trim()),
                                          Integer.parseInt(parts[2].trim()),
                                          Integer.parseInt(parts[3].trim()));
                }
        }
}
