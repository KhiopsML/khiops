// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

package normGUI.engine;

import java.awt.Font;
import java.awt.Insets;
import javax.swing.Icon;
import javax.swing.JButton;
import javax.swing.KeyStroke;
import javax.swing.SwingConstants;

/**
 * Definit une action utilisateur
 */
public class GUIAction extends GUIObject
{
        /**
         * Indique si l'action est de type "Button" ou "SmallButton"
         */
        public boolean isButton() { return getStyle().equals("Button") || getStyle().equals("SmallButton"); };

        /**
         * Creation d'un widget bouton selon les specification de l'action
         *
         * @return Le bouton cree
         */
        public JButton createButton()
        {
                JButton actionButton;
                if (getStyle().equals("SmallButton")) {
                        // On utilise un bouton de reference, dont on reduit ensuite la taille de la
                        // police
                        actionButton = new JButton("");
                        Font buttonFont = actionButton.getFont();
                        Font smallButtonFont =
                          new Font(buttonFont.getName(), buttonFont.getStyle(), (int)(0.9 * buttonFont.getSize()));
                        actionButton.setFont(smallButtonFont);
                        actionButton.setText(getLabel());
                        actionButton.setMargin(new Insets(3, 6, 3, 6));
                } else
                        actionButton = new JButton(getLabel());
                applyOptionalIcon(actionButton);
                actionButton.setActionCommand(getIdentifier());
                if (getShortCut() != ' ')
                        actionButton.setMnemonic((int)getShortCut());
                setComponentHelpText(actionButton);
                return actionButton;
        };

        /**
         * Applique l'icone SVG optionnelle au bouton d'action
         */
        private void applyOptionalIcon(JButton actionButton)
        {
                Icon icon = GUIIconLoader.loadSvgIcon(getIcon(), null, null);
                if (icon != null) {
                        actionButton.setIcon(icon);
                        actionButton.setIconTextGap(8);
                        actionButton.setHorizontalTextPosition(SwingConstants.RIGHT);
                }
        }

        /**
         * Cle d'acceleration associee a l'action
         */
        private String sAccelKey;

        /**
         * Renvoie la cle d'acceleration
         *
         * @return La cle d'acceleration
         */
        public String getAccelKey() { return sAccelKey; }

        /**
         * Renvoie le raccourci de menu adapte a la plateforme
         */
        public KeyStroke getMenuAccelerator()
        {
                String accelKey = sAccelKey;

                // Utiliser Command au lieu de Control pour les raccourcis sur macOS.
                // Il n'est donc pas possible de definir un raccourci de menu utilisant Control sur macOS.
                if (accelKey != null && System.getProperty("os.name").startsWith("Mac"))
                        accelKey = accelKey.replaceAll("(^|\\s)(control|ctrl)(?=\\s)", "$1meta");
                return KeyStroke.getKeyStroke(accelKey);
        }

        /**
         * Modifie de la cle d'acceleration
         *
         * @param sValue La nouvelle cle d'acceleration
         */
        public void setAccelKey(String sValue) { sAccelKey = sValue; }

        /**
         * Chemin complet de l'icone optionnelle des styles Button et SmallButton
         */
        private String sIcon = "";

        /**
         * Renvoie le chemin de l'icone optionnelle
         */
        public String getIcon() { return sIcon; }

        /**
         * Modifie le chemin de l'icone, sans effet sur les menus ni sur les parametres
         */
        public void setIcon(String sValue) { sIcon = sValue; }
}
