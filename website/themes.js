const themes = {White:'#ffffff', Ivory:'#fbf5e8', Mist:'#dce9ed', Slate:'#485567', Dusk:'#302b40', Dark:'#191b20'};
const preview = document.querySelector('#preview');
const choices = document.querySelector('#choices');
for (const [name, color] of Object.entries(themes)) {
  const button = document.createElement('button');
  button.title = name;
  button.setAttribute('aria-label', name);
  button.setAttribute('aria-pressed', String(name === 'Mist'));
  button.style.setProperty('--swatch', color);
  button.onclick = () => {
    choices.querySelector('[aria-pressed=true]').setAttribute('aria-pressed', 'false');
    button.setAttribute('aria-pressed', 'true');
    preview.src = 'images/' + name.toLowerCase() + '.png';
    preview.alt = 'RuKeyboard in ' + name + ' in Bind mode with Phonetic selected and P highlighting п';
    document.querySelector('#theme').value = name;
  };
  choices.append(button);
}
