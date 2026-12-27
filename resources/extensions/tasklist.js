/**
 * Interactive Task List Support for LgnReader
 *
 * Enables clicking checkboxes in the preview to toggle their state
 * in the source document.
 */
(function () {
  function bindCheckboxes() {
    var taskListItems = document.getElementsByClassName('task-list-item');
    for (var i = 0; i < taskListItems.length; i++) {
      var inputs = taskListItems[i].getElementsByTagName('input');
      for (var j = 0; j < inputs.length; j++) {
        var input = inputs[j];
        if (input.getAttribute('data-lgn-bound') === '1')
          break;
        input.setAttribute('data-lgn-bound', '1');
        input.disabled = false;
        input.addEventListener('click', function(e) {
          e.preventDefault();
          var checkbox = e.target;
          var index = checkbox.getAttribute('data-checkbox-index');
          if (index !== null) {
            window.location = 'x-windown-checkbox://toggle/' + index;
          }
        });
        break;
      }
    }
  }

  window.lgnInitTaskList = bindCheckboxes;
  if (document.readyState === 'loading')
    document.addEventListener('DOMContentLoaded', bindCheckboxes);
  else
    bindCheckboxes();
})();
