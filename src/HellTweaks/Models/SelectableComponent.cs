using HellTweaks.Core;

namespace HellTweaks.Models;

/// <summary>Элемент списка удаления с флажком для привязки к UI.</summary>
public sealed class SelectableComponent
{
    public SelectableComponent(ComponentItem item, bool selected)
    {
        Item = item;
        IsSelected = selected;
    }

    public ComponentItem Item { get; }
    public bool IsSelected { get; set; }

    public string Title => Item.Title;
    public string Description => Item.Description;
    public string KindText => Item.Kind switch
    {
        ComponentKind.AppX => "приложение",
        ComponentKind.Capability => "компонент",
        ComponentKind.Feature => "функция Windows",
        _ => "",
    };
}
